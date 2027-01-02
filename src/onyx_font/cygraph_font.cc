#include <onyx_font/cygraph_font.hh>

#include "embedded_files.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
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
        // In cygraph_face's order, as data/fonts/cygraph/ is embedded
        constexpr std::array<std::string_view, 61> names = {
            "Alps10Font", "Georgianfont", "Alps7Font", "Alps8Font", "Alps9Font", "Antiquefont", "Font36",
            "Courierfont", "Blcksnsffont", "Blockfont", "Lcdfont", "Boldfont", "Alps11Font", "Bigseriffont",
            "Modernfont", "Ocrfont", "Cntdownfont", "Computerfont", "Futurefont", "Gaelicfont", "Font44",
            "Font8X10", "Alpsfont", "Cyrillicfont", "Alps6Font", "Scribblefont", "Scriptfont",
            "Script2Font", "Dragonfont", "Font30", "Sidefont", "Font3Q", "Similitefont", "Italicfont",
            "Font8X11Sns", "Sanseriffont", "Medievalfont", "Font8X8Thin", "Hollowfont", "Frankfrtfont",
            "Fresnofont", "Oldengfont", "Broadwayfont", "Hebrewfont", "Italicsfont", "Ittfont", "Superfont",
            "Greekfont", "Romanfont", "Thaifont", "Thinfont", "Hugefont", "Hylasfont", "Ocr2Font",
            "Smallfont", "Font8X14Thi", "Smalcapsfont", "Stretchfont", "Senaplfont", "Decofont",
            "Hearstfont",
        };

        std::size_t index_of(cygraph_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < names.size(), "No Cyest Graph font", static_cast<int>(face));
            return index;
        }

        bitmap_font load(std::string_view name, std::span<const std::uint8_t> file) {
            using internal::game::game_glyph;
            const internal::game::reader in(file, name);
            const int width = in.u8(0);
            const int rows = in.u8(1);
            in.require(width > 0 && width <= 8 && rows > 0, "is", width, "x", rows);
            const std::size_t glyph_bytes = static_cast<std::size_t>(rows);
            in.require(file.size() == 2 + 256 * glyph_bytes, "is", file.size(), "bytes, not", 2 + 256 * glyph_bytes);

            // OutTextXY draws one bit more than the width, of a row's 8, and moves by the width
            const int drawn = std::min(width + 1, 8);
            std::vector<game_glyph> glyphs;
            glyphs.reserve(256);
            for (std::size_t i = 0; i < 256; ++i) {
                game_glyph g;
                g.width = drawn;
                g.height = rows;
                g.gap = width - drawn;
                g.pixels = internal::game::unpack(in, 2 + i * glyph_bytes, drawn, rows, 1, bit_order::msb_first, 1);
                glyphs.push_back(std::move(g));
            }

            internal::game::font_desc desc;
            desc.name = std::string(name);
            desc.cell_height = rows;
            desc.encoding = charset::cp437;
            return internal::game::make_font(desc, U'\0', std::move(glyphs));
        }
    }

    std::span<const std::uint8_t> cygraph_font_file(cygraph_face face) {
        return internal::embedded::cygraph_file(index_of(face));
    }

    const bitmap_font& cygraph_font(cygraph_face face) {
        static const std::vector<bitmap_font> fonts = [] {
            std::vector<bitmap_font> out;
            out.reserve(names.size());
            for (std::size_t i = 0; i < names.size(); ++i) {
                out.push_back(load(names[i], internal::embedded::cygraph_file(i)));
            }
            return out;
        }();
        return fonts[index_of(face)];
    }
} // namespace onyx_font
