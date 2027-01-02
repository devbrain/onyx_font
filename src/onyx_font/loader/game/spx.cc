//
// Created by igor on 02/01/2027.
//
// The SPX Library's fonts (Scott D. Ramsay's SPX 3.0, a VGA game library for Turbo Pascal, 1993),
// read as its SPX_SFN unit draws them; and Pix2's (Jonathan Nicolas and others' Pix2 1.4, 1997),
// read as its PixWrite draws them.
//

#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // =====================================================================
        // SPX font (.SFN): 256 u32 offsets from the file's start, 0 for a code without a glyph;
        // at each a VSP sprite, a u16 width, a u16 height and the pixels, 0 transparent
        //
        // A glyph is drawn from the top at the pen, which then moves by the rightmost column of
        // its ink plus 2, or by its width plus 1 without ink. A space the font lacks moves the pen
        // by half its widest glyph, rounded up; any other code it lacks by nothing.
        // =====================================================================
        constexpr std::string_view spx_name = "SPX font";
        constexpr std::size_t spx_table = 256 * 4;

        struct spx_sprite {
            char32_t code = 0;
            std::size_t at = 0;
            int width = 0;
            int height = 0;
        };

        std::vector<spx_sprite> read_spx(const reader& in) {
            in.require(in.size() > spx_table, "the file is too short for its table and a glyph");
            std::vector<spx_sprite> sprites;
            for (std::size_t c = 0; c < 256; ++c) {
                const std::uint32_t at = in.u32(c * 4);
                if (at == 0) {
                    continue;
                }
                in.require(at >= spx_table, "code", c, "starts at", at, ", inside the table");
                spx_sprite s;
                s.code = static_cast<char32_t>(c);
                s.at = at;
                s.width = in.u16(at);
                s.height = in.u16(at + 2);
                in.require(s.width > 0 && s.height > 0, "code", c, "is", s.width, "x", s.height);
                (void)in.bytes(at + 4, static_cast<std::size_t>(s.width) * static_cast<std::size_t>(s.height));
                sprites.push_back(s);
            }
            in.require(!sprites.empty(), "the font has no glyphs");
            return sprites;
        }

        // =====================================================================
        // Pix2 font (.FNT): Pascal's PixFont record, 8385 bytes
        //
        //   u8 pixels[127][8][8] | u8 width | u8 height | u8 widths[127] | u8 heights[127] | u8 mono
        //
        // Codes 1 to 127, a pixel a byte, rows first; a glyph uses the top left of its 8 x 8, as
        // wide and high as its own width and height. A mono font draws every pixel not 0 in one
        // colour, another its pixels' own colours, 0 transparent. The pen moves by the glyph's
        // width plus 1.
        // =====================================================================
        constexpr std::string_view pix2_name = "Pix2 font";
        constexpr std::size_t pix2_glyphs = 127;
        constexpr std::size_t pix2_widths = pix2_glyphs * 64 + 2;
        constexpr std::size_t pix2_heights = pix2_widths + pix2_glyphs;
        constexpr std::size_t pix2_mono = pix2_heights + pix2_glyphs;
        constexpr std::size_t pix2_size = pix2_mono + 1;

        void check_pix2(const reader& in) {
            in.require(in.size() == pix2_size, "the file is", in.size(), "bytes, not", pix2_size);
            in.require(in.u8(pix2_mono) <= 1, "the mono flag is", in.u8(pix2_mono));
            in.require(in.u8(pix2_widths - 2) <= 8 && in.u8(pix2_widths - 1) <= 8, "the font is larger than 8 x 8");
            for (std::size_t i = 0; i < pix2_glyphs; ++i) {
                in.require(in.u8(pix2_widths + i) <= 8 && in.u8(pix2_heights + i) <= 8, "code", i + 1,
                           "is larger than 8 x 8");
            }
        }
    }

    bool sniff_spx_sfn(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_spx(reader(d, spx_name)); });
    }

    bitmap_font load_spx_sfn(std::span<const std::uint8_t> data) {
        return load_spx_sfn(data, std::string(spx_name));
    }

    bitmap_font load_spx_sfn(std::span<const std::uint8_t> data, std::string name) {
        const reader in(data, spx_name);
        const auto sprites = read_spx(in);
        std::vector<code_glyph> codes;
        std::vector<game_glyph> glyphs;
        int widest = 0;
        int tallest = 0;
        bool space = false;
        for (const auto& s : sprites) {
            widest = std::max(widest, s.width);
            tallest = std::max(tallest, s.height);
            space = space || s.code == U' ';
            game_glyph g;
            g.width = s.width;
            g.height = s.height;
            g.pixels = unpack(in, s.at + 4, s.width, s.height, 8, bit_order::msb_first);
            int right = -1;
            for (int y = 0; y < g.height; ++y) {
                for (int x = right + 1; x < g.width; ++x) {
                    if (g.pixels[static_cast<std::size_t>(y * g.width + x)] != 0) {
                        right = x;
                    }
                }
            }
            if (right >= 0) {
                g = g.resized(right + 1, g.height, 0);
                g.gap = 1;
            } else {
                g = game_glyph::blank(s.width + 1);
            }
            codes.push_back({s.code, static_cast<std::uint32_t>(glyphs.size())});
            glyphs.push_back(std::move(g));
        }
        if (!space) {
            codes.insert(std::lower_bound(codes.begin(), codes.end(), U' ',
                                          [](const code_glyph& e, char32_t c) { return e.code < c; }),
                         {U' ', static_cast<std::uint32_t>(glyphs.size())});
            glyphs.push_back(game_glyph::blank((widest + 1) / 2));
        }
        font_desc desc;
        desc.name = std::move(name);
        desc.bits_per_pixel = 8;
        desc.cell_height = tallest;
        desc.encoding = charset::cp437;
        return make_font(desc, std::move(codes), std::move(glyphs));
    }

    bool sniff_pix2(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { check_pix2(reader(d, pix2_name)); });
    }

    bitmap_font load_pix2(std::span<const std::uint8_t> data) {
        return load_pix2(data, std::string(pix2_name));
    }

    bitmap_font load_pix2(std::span<const std::uint8_t> data, std::string name) {
        const reader in(data, pix2_name);
        check_pix2(in);
        const bool mono = in.u8(pix2_mono) != 0;
        std::vector<game_glyph> glyphs;
        glyphs.reserve(pix2_glyphs);
        for (std::size_t i = 0; i < pix2_glyphs; ++i) {
            game_glyph g;
            g.width = in.u8(pix2_widths + i);
            g.height = in.u8(pix2_heights + i);
            g.gap = 1;
            g.pixels = unpack(in, i * 64, g.width, g.height, 8, bit_order::msb_first, 8);
            if (mono) {
                for (auto& p : g.pixels) {
                    p = p != 0 ? 1 : 0;
                }
            }
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = std::move(name);
        desc.bits_per_pixel = mono ? 1 : 8;
        desc.cell_height = in.u8(pix2_widths - 1);
        desc.encoding = charset::cp437;
        return make_font(desc, U'\x01', std::move(glyphs));
    }
}
