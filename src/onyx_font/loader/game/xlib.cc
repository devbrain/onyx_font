//
// Created by igor on 31/12/2026.
//
// XLIB's user fonts (Themie Gouthas' XLIB, a Mode X library for DOS, 1992-1993, and Tristan
// Tarrant's Pascal conversion), read as its XCharPut draws them.
//

#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // =====================================================================
        // XLIB font: up to 256 glyphs, a byte a row, pixel 0 in bit 0
        //
        //   u16 first code | u8 height | u8 width | per glyph: height rows [| u8 width]
        //
        // XLIB keeps only the first code's low byte. A width of 0 makes the font proportional:
        // each glyph's rows are followed by its own width. The glyphs run to the end of the file. XCharPut draws every lit bit of a row and
        // moves on by the width, so ink past it runs into the next character's cell.
        // =====================================================================
        constexpr std::string_view xlib_name = "XLIB font";
        constexpr std::size_t xlib_data = 4;

        struct xlib_layout {
            char32_t first = 0;
            int height = 0;
            int width = 0;                  ///< 0: each glyph has its own
            std::size_t glyph_bytes = 0;
            std::size_t count = 0;
        };

        xlib_layout read_xlib(const reader& in) {
            in.require(in.size() > xlib_data, "the file is too short for the header and a glyph");
            xlib_layout layout;
            layout.first = in.u8(0);
            layout.height = in.u8(2);
            layout.width = in.u8(3);
            in.require(layout.height > 0, "the glyphs have no rows");
            in.require(layout.width <= 8, "the glyphs are", layout.width, "pixels wide, more than a byte");
            layout.glyph_bytes = static_cast<std::size_t>(layout.height) + (layout.width == 0 ? 1u : 0u);
            in.require((in.size() - xlib_data) % layout.glyph_bytes == 0, "the file's", in.size(),
                       "bytes are not 4 and glyphs of", layout.glyph_bytes, "bytes");
            layout.count = (in.size() - xlib_data) / layout.glyph_bytes;
            in.require(layout.first + layout.count <= 256, "the glyphs run past code 255");
            if (layout.width == 0) {
                for (std::size_t i = 0; i < layout.count; ++i) {
                    const std::size_t at = xlib_data + i * layout.glyph_bytes;
                    const auto width = in.u8(at + static_cast<std::size_t>(layout.height));
                    in.require(width <= 8, "glyph", i, "is", width, "pixels wide, more than a byte");
                }
            }
            return layout;
        }
    }

    bool sniff_xlib(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_xlib(reader(d, xlib_name)); });
    }

    bitmap_font load_xlib(std::span<const std::uint8_t> data) {
        return load_xlib(data, std::string(xlib_name));
    }

    bitmap_font load_xlib(std::span<const std::uint8_t> data, std::string name) {
        const reader in(data, xlib_name);
        const auto layout = read_xlib(in);
        std::vector<game_glyph> glyphs;
        for (std::size_t i = 0; i < layout.count; ++i) {
            const std::size_t at = xlib_data + i * layout.glyph_bytes;
            const int advance = layout.width != 0 ? layout.width : in.u8(at + static_cast<std::size_t>(layout.height));
            // Drawn as wide as its ink, which may pass its advance
            int ink = 0;
            for (int y = 0; y < layout.height; ++y) {
                ink |= in.u8(at + static_cast<std::size_t>(y));
            }
            int inked = 0;
            while (ink >> inked != 0) {
                ++inked;
            }
            game_glyph g;
            g.width = std::max(advance, inked);
            g.height = layout.height;
            g.gap = advance - g.width;
            g.pixels = unpack(in, at, g.width, g.height, 1, bit_order::lsb_first, 1);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = std::move(name);
        desc.cell_height = layout.height;
        desc.encoding = charset::cp437;
        return make_font(desc, layout.first, std::move(glyphs));
    }
}
