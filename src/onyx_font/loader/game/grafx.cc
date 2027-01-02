//
// Created by igor on 02/01/2027.
//
// GrafX's fonts (Stefan Goehler's GrafX 1.4, a VESA graphics unit for Turbo Pascal, 1996-1998),
// read as its writexy draws them.
//

#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"
#include "loader/loaders.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>

namespace onyx_font::internal::game {
    namespace {
        // =====================================================================
        // GrafX font: a 64-byte header, then the glyphs of the codes startchar to endchar
        //
        //   string[11] 'GSCharset>>' | u16 version | string[20] name | u8 charsize | u8 height |
        //   u8 width | u8 type | u8 colordepth | u16 startchar | u16 endchar | u8 distance |
        //   u16 memsize | 17 reserved bytes
        //
        // Type 2, 1 bit: height rows a glyph, a byte a row with the leftmost pixel in bit 0; the pen
        // moves by the width and the distance. Type 3, 8 bits: a u16 per code, where its record
        // starts counted from the table's end; a record is a u8 x and a u8 y offset, a u16 width
        // less one, a u16 height and the pixels, 0 transparent; the pen moves by the stored width
        // and the distance, and by the header's width for a space or a glyph the stored width of
        // which is 0. The records are read to the file's end: HYENA's memsize, which GrafX reads,
        // stops short of its last four. Type 1: a vector font (gscharset_vector_loader).
        // =====================================================================
        constexpr std::string_view gscharset_name = "GrafX font";
        constexpr std::string_view signature = "GSCharset>>";
        constexpr std::size_t header_size = 64;

        struct gscharset_header {
            std::string name;
            int charsize = 0;
            int height = 0;
            int width = 0;
            int type = 0;
            int depth = 0;
            int first = 0;
            int last = 0;
            int distance = 0;
            int memsize = 0;
        };

        // A Pascal string: a length byte, then up to @p capacity letters
        std::string pascal_string(const reader& in, std::size_t offset, std::size_t capacity) {
            const std::size_t length = std::min<std::size_t>(in.u8(offset), capacity);
            const auto bytes = in.bytes(offset + 1, length);
            return {bytes.begin(), bytes.end()};
        }

        gscharset_header read_header(const reader& in) {
            in.require(in.size() >= header_size, "the file is shorter than the header");
            in.require(in.u8(0) == signature.size() && pascal_string(in, 0, 11) == signature,
                       "the file does not start with 'GSCharset>>'");
            gscharset_header h;
            h.name = pascal_string(in, 14, 20);
            h.charsize = in.u8(35);
            h.height = in.u8(36);
            h.width = in.u8(37);
            h.type = in.u8(38);
            h.depth = in.u8(39);
            h.first = in.u16(40);
            h.last = in.u16(42);
            h.distance = in.u8(44);
            h.memsize = in.u16(45);
            in.require(h.first <= h.last && h.last <= 255, "the codes", h.first, "to", h.last, "are not bytes");
            return h;
        }

        std::size_t code_count(const gscharset_header& h) {
            return static_cast<std::size_t>(h.last - h.first + 1);
        }

        void check_bitmap(const reader& in, const gscharset_header& h) {
            if (h.type == 2) {
                in.require(h.depth == 1, "a bitmap font of", h.depth, "bits, not 1");
                in.require(h.width > 0 && h.width <= 8 && h.height > 0, "glyphs of", h.width, "x", h.height);
                in.require(in.size() >= header_size + code_count(h) * static_cast<std::size_t>(h.height),
                           "the glyphs run past the file's end");
                return;
            }
            in.require(h.type == 3, "a font of type", h.type, ", not a bitmap one");
            in.require(h.depth == 8, "an 8-bit font of", h.depth, "bits");
            in.require(in.size() >= header_size + static_cast<std::size_t>(h.memsize),
                       "the glyphs run past the file's end");
            const std::size_t table = code_count(h) * 2;
            for (std::size_t i = 0; i < code_count(h); ++i) {
                const std::size_t at = header_size + table + in.u16(header_size + i * 2);
                const std::size_t pixels = (static_cast<std::size_t>(in.u16(at + 2)) + 1) * in.u16(at + 4);
                (void)in.bytes(at + 6, pixels);
            }
        }

        bitmap_font load_1bit(const reader& in, const gscharset_header& h) {
            std::vector<game_glyph> glyphs;
            glyphs.reserve(code_count(h));
            for (std::size_t i = 0; i < code_count(h); ++i) {
                game_glyph g;
                g.width = h.width;
                g.height = h.height;
                g.pixels = unpack(in, header_size + i * static_cast<std::size_t>(h.height), h.width, h.height, 1,
                                  bit_order::lsb_first, 1);
                glyphs.push_back(std::move(g));
            }
            font_desc desc;
            desc.name = h.name;
            desc.cell_height = h.height;
            desc.gap = h.distance;
            desc.encoding = charset::cp437;
            return make_font(desc, static_cast<char32_t>(h.first), std::move(glyphs));
        }

        bitmap_font load_8bit(const reader& in, const gscharset_header& h) {
            const std::size_t table = code_count(h) * 2;
            std::vector<game_glyph> glyphs;
            glyphs.reserve(code_count(h));
            for (std::size_t i = 0; i < code_count(h); ++i) {
                const std::size_t at = header_size + table + in.u16(header_size + i * 2);
                const int stored = in.u16(at + 2);
                if (h.first + static_cast<int>(i) == 32 || stored == 0) {
                    glyphs.push_back(game_glyph::blank(h.width));
                    continue;
                }
                const int x = in.u8(at);
                const int width = stored + 1;
                game_glyph g;
                g.y_offset = in.u8(at + 1);
                g.height = in.u16(at + 4);
                g.width = x + width;
                g.gap = stored + h.distance - g.width;
                g.pixels.assign(static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height), 0);
                const auto pixels = in.bytes(at + 6, static_cast<std::size_t>(width * g.height));
                for (int y = 0; y < g.height; ++y) {
                    std::copy_n(pixels.begin() + y * width, width, g.pixels.begin() + y * g.width + x);
                }
                glyphs.push_back(std::move(g));
            }
            font_desc desc;
            desc.name = h.name;
            desc.bits_per_pixel = 8;
            desc.cell_height = h.height;
            desc.encoding = charset::cp437;
            return make_font(desc, static_cast<char32_t>(h.first), std::move(glyphs));
        }
    }

    bool sniff_gscharset(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) {
            const reader in(d, gscharset_name);
            check_bitmap(in, read_header(in));
        });
    }

    bitmap_font load_gscharset(std::span<const std::uint8_t> data) {
        const reader in(data, gscharset_name);
        const auto h = read_header(in);
        check_bitmap(in, h);
        return h.type == 2 ? load_1bit(in, h) : load_8bit(in, h);
    }
}

namespace onyx_font::internal {
    namespace {
        // =====================================================================
        // GrafX vector font (type 1): per code, a u8 count of points, then the points, each a u8 x,
        // a u8 y, a u8 that stops the line to the next point when not 0, and a reserved byte
        //
        // writexy draws, charsize being the size a point's unit is a pixel at: a line from each
        // point to the next unless it stops; the pen then moves by the widest x of the points after
        // the first, plus charsize * charsize / 12; a space by charsize * charsize / 7 plus that.
        // A code without points draws nothing. The text's height is the lowest point of T, after its
        // first, where its baseline is taken. GrafX keeps 16 points a code, and takes the points
        // past them from the next code's; they are read here from the file.
        // =====================================================================
        struct point {
            int x = 0;
            int y = 0;
            bool stop = false;
        };

        struct vector_layout {
            game::gscharset_header header;
            std::vector<std::vector<point>> glyphs; ///< codes first to last
        };

        vector_layout read_vector(std::span<const uint8_t> data) {
            const game::reader in(data, game::gscharset_name);
            vector_layout layout;
            layout.header = game::read_header(in);
            const auto& h = layout.header;
            in.require(h.type == 1, "a font of type", h.type, ", not a vector one");
            in.require(h.charsize > 0, "a vector font of size 0");
            std::size_t at = game::header_size;
            for (int code = h.first; code <= h.last; ++code) {
                const int count = in.u8(at);
                std::vector<point> points;
                for (int k = 0; k < count; ++k) {
                    const std::size_t p = at + 1 + static_cast<std::size_t>(k) * 4;
                    points.push_back({in.u8(p), in.u8(p + 1), in.u8(p + 2) != 0});
                }
                at += 1 + static_cast<std::size_t>(count) * 4;
                layout.glyphs.push_back(std::move(points));
            }
            return layout;
        }

        int8_t to_delta(int v) {
            ENFORCE(v >= std::numeric_limits<int8_t>::min() && v <= std::numeric_limits<int8_t>::max(),
                    game::gscharset_name, ": a point", v, "units away");
            return static_cast<int8_t>(v);
        }
    }

    bool gscharset_vector_loader::sniff(std::span<const uint8_t> data) noexcept {
        return game::accepts(data, [](std::span<const std::uint8_t> d) { (void)read_vector(d); });
    }

    vector_font gscharset_vector_loader::load(std::span<const uint8_t> data) {
        const auto layout = read_vector(data);
        const auto& h = layout.header;
        const int gap = h.charsize * h.charsize / 12;
        const auto points_of = [&](int code) -> const std::vector<point>* {
            return code >= h.first && code <= h.last ? &layout.glyphs[static_cast<std::size_t>(code - h.first)]
                                                     : nullptr;
        };

        // The baseline: the lowest point of T after its first; else the lowest point
        int lowest = 0;
        for (const auto& points : layout.glyphs) {
            for (const auto& p : points) {
                lowest = std::max(lowest, p.y);
            }
        }
        int baseline = lowest;
        if (const auto* t = points_of('T'); t != nullptr && t->size() > 1) {
            baseline = 0;
            for (std::size_t k = 1; k < t->size(); ++k) {
                baseline = std::max(baseline, (*t)[k].y);
            }
        }

        vector_font font;
        font.m_name = h.name;
        font.m_charset = charset::cp437;
        // writexy draws a space whether the font has one or not
        font.m_first_char = static_cast<uint8_t>(std::min(h.first, 32));
        font.m_last_char = static_cast<uint8_t>(h.last);
        font.m_metrics.ascent = static_cast<int16_t>(baseline);
        font.m_metrics.descent = static_cast<int16_t>(baseline - lowest);
        font.m_metrics.baseline = 0;
        font.m_metrics.pixel_height = static_cast<uint16_t>(lowest);
        long width_sum = 0;
        int drawn = 0;
        for (int code = font.m_first_char; code <= font.m_last_char; ++code) {
            vector_glyph glyph;
            const auto* points = points_of(code);
            if (code == 32) {
                glyph.width = static_cast<uint16_t>(h.charsize * h.charsize / 7 + gap);
            } else if (points == nullptr || points->empty()) {
                glyph.width = static_cast<uint16_t>(gap);
            } else {
                int widest = 0;
                for (std::size_t k = 0; k < points->size(); ++k) {
                    const auto& p = (*points)[k];
                    const point from = k == 0 ? point{0, baseline, true} : (*points)[k - 1];
                    glyph.strokes.push_back({from.stop ? stroke_type::MOVE_TO : stroke_type::LINE_TO,
                                             to_delta(p.x - from.x), to_delta(p.y - from.y)});
                    if (k > 0) {
                        widest = std::max(widest, p.x);
                    }
                }
                glyph.width = static_cast<uint16_t>(widest + gap);
                width_sum += glyph.width;
                ++drawn;
            }
            font.m_metrics.max_width = std::max(font.m_metrics.max_width, glyph.width);
            font.m_glyphs.push_back(std::move(glyph));
        }
        font.m_metrics.avg_width = drawn > 0 ? static_cast<uint16_t>(width_sum / drawn) : 0;
        font.m_default_char = points_of('?') != nullptr ? static_cast<uint8_t>('?') : font.m_first_char;
        return font;
    }
}
