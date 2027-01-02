#include <onyx_font/chen_font.hh>

#include "embedded_files.hh"
#include "loader/game/game_font.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <failsafe/enforce.hh>

namespace onyx_font {
    namespace {
        enum class codes {
            ascii,            // the 96 codes from 32
            cp437,            // the 256 codes from 0
            digits_capitals,  // 0 to 9, then A to Z
            chinese           // the 45 codes from 97
        };

        struct face_desc {
            std::string_view name; // the file's name, without .FNT
            int width;             // the pen's move in a fixed font
            int rows;
            bool proportional;
            codes layout;
        };

        // In chen_face's order, as data/fonts/chen/ is embedded
        constexpr std::array<face_desc, 34> faces = {{
            {"0606", 6, 6, false, codes::ascii},
            {"0608", 6, 8, false, codes::ascii},
            {"0808ART", 8, 8, false, codes::ascii},
            {"0808COM", 8, 8, false, codes::ascii},
            {"0808OLD", 8, 8, false, codes::ascii},
            {"0808ONE#", 8, 8, true, codes::ascii},
            {"0808SIM#", 8, 8, true, codes::ascii},
            {"0808SPC", 8, 8, false, codes::ascii},
            {"0808SPC2", 8, 8, false, codes::ascii},
            {"0812ONE", 8, 12, false, codes::ascii},
            {"0814ONE", 8, 14, false, codes::ascii},
            {"0912SYS", 9, 12, false, codes::cp437},
            {"0916COM", 9, 16, false, codes::ascii},
            {"0916COUR", 9, 16, false, codes::ascii},
            {"0916OLD", 9, 16, false, codes::ascii},
            {"0916ROM", 9, 16, false, codes::cp437},
            {"0916SYS", 9, 16, false, codes::cp437},
            {"1212SIM#", 12, 12, true, codes::ascii},
            {"1216ROM#", 12, 16, true, codes::ascii},
            {"1616BLD#", 16, 16, true, codes::ascii},
            {"1616CHN", 16, 16, false, codes::chinese},
            {"1616COM", 16, 16, false, codes::ascii},
            {"1616CUT", 16, 16, false, codes::ascii},
            {"1616GTH#", 16, 16, true, codes::ascii},
            {"1616HND", 16, 16, false, codes::ascii},
            {"1616LCD", 16, 16, false, codes::digits_capitals},
            {"1616OLD", 16, 16, false, codes::ascii},
            {"1616ROM#", 16, 16, true, codes::ascii},
            {"1616SIM#", 16, 16, true, codes::ascii},
            {"1616SPC", 16, 16, false, codes::ascii},
            {"1616SPC2", 16, 16, false, codes::ascii},
            {"2424BLD", 24, 24, false, codes::digits_capitals},
            {"2424ROM", 24, 24, false, codes::digits_capitals},
            {"2424ROUD", 24, 24, false, codes::digits_capitals},
        }};

        std::size_t index_of(chen_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < faces.size(), "No Chen font", static_cast<int>(face));
            return index;
        }

        std::size_t glyph_count(codes layout) {
            switch (layout) {
                case codes::ascii: return 96;
                case codes::cp437: return 256;
                case codes::digits_capitals: return 36;
                case codes::chinese: return 45;
            }
            return 0;
        }

        // The rightmost column with ink, or -1
        int rightmost_ink(const internal::game::game_glyph& g) {
            int right = -1;
            for (int y = 0; y < g.height; ++y) {
                for (int x = right + 1; x < g.width; ++x) {
                    if (g.pixels[static_cast<std::size_t>(y * g.width + x)] != 0) {
                        right = x;
                    }
                }
            }
            return right;
        }

        // The pixels' first width columns
        internal::game::game_glyph cut(const internal::game::game_glyph& g, int width) {
            ENFORCE(rightmost_ink(g) < width, "a glyph inks past its font's width");
            return g.resized(width, g.height, 0);
        }

        bitmap_font load(const face_desc& face, std::span<const std::uint8_t> file) {
            using internal::game::game_glyph;
            const internal::game::reader in(file, face.name);
            // 8 bits a row for the 9-pixel fonts, whole bytes for the others
            const int stored = face.width == 9 ? 8 : (face.width + 7) / 8 * 8;
            const std::size_t row_bytes = static_cast<std::size_t>(stored / 8);
            const std::size_t glyph_bytes = row_bytes * static_cast<std::size_t>(face.rows);
            const std::size_t count = glyph_count(face.layout);
            in.require(file.size() == count * glyph_bytes, "is", file.size(), "bytes, not", count * glyph_bytes);

            std::vector<game_glyph> glyphs;
            glyphs.reserve(count + 1);
            for (std::size_t i = 0; i < count; ++i) {
                game_glyph g;
                g.width = stored;
                g.height = face.rows;
                g.pixels = internal::game::unpack(in, i * glyph_bytes, stored, face.rows, 1, bit_order::msb_first,
                                                  row_bytes);
                if (face.proportional) {
                    // The ink's rightmost column plus 2; half the stored width without ink
                    if (const int right = rightmost_ink(g); right >= 0) {
                        g = g.resized(right + 1, face.rows, 0);
                        g.gap = 1;
                    } else {
                        g = game_glyph::blank(stored / 2);
                    }
                } else if (stored > face.width) {
                    g = cut(g, face.width);
                } else {
                    g.gap = face.width - stored;
                }
                glyphs.push_back(std::move(g));
            }

            internal::game::font_desc desc;
            desc.name = std::string(face.name);
            desc.cell_height = face.rows;
            desc.encoding = charset::cp437;
            switch (face.layout) {
                case codes::ascii: return internal::game::make_font(desc, U' ', std::move(glyphs));
                case codes::cp437: return internal::game::make_font(desc, U'\0', std::move(glyphs));
                case codes::digits_capitals:
                case codes::chinese: break;
            }

            // A space as wide as the font, after the glyphs
            std::vector<code_glyph> map;
            map.push_back({U' ', static_cast<std::uint32_t>(count)});
            if (face.layout == codes::digits_capitals) {
                for (std::uint32_t i = 0; i < 10; ++i) {
                    map.push_back({U'0' + i, i});
                }
                for (std::uint32_t i = 0; i < 26; ++i) {
                    map.push_back({U'A' + i, 10 + i});
                }
            } else {
                for (std::uint32_t i = 0; i < count; ++i) {
                    map.push_back({U'a' + i, i});
                }
            }
            glyphs.push_back(game_glyph::blank(face.width));
            return internal::game::make_font(desc, std::move(map), std::move(glyphs));
        }
    }

    std::span<const std::uint8_t> chen_font_file(chen_face face) {
        return internal::embedded::chen_file(index_of(face));
    }

    const bitmap_font& chen_font(chen_face face) {
        static const std::vector<bitmap_font> fonts = [] {
            std::vector<bitmap_font> out;
            out.reserve(faces.size());
            for (std::size_t i = 0; i < faces.size(); ++i) {
                out.push_back(load(faces[i], internal::embedded::chen_file(i)));
            }
            return out;
        }();
        return fonts[index_of(face)];
    }
} // namespace onyx_font
