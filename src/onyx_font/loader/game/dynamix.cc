//
// Created by igor on 06/12/2026.
//
// Dynamix fonts (ported from Nyerguds' Westwood Font Editor 1.15, WTFPL: FontFileDynV1-V6,
// FontFileDynSQ5).
//

#include "loader/game/decompress.hh"
#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // Where a glyph is, and how wide
        struct glyph_place {
            std::size_t offset = 0;
            int width = 0;
        };

        // =====================================================================
        // Dynamix v1a / v1b: 96 glyphs of 8 x height from code 0x20, 1 bit stored in 2 (v1a) or 4 (v1b)
        // bits, each 0 or all bits set. No header: the height is the file size's (Pete Rose Pennant
        // Fever, Skyfox II, Arctic Fox)
        // =====================================================================
        constexpr std::string_view dyn_v1a_name = "DYN v1a";
        constexpr std::string_view dyn_v1b_name = "DYN v1b";
        constexpr std::size_t dyn_v1_glyphs = 0x60;
        constexpr char32_t dyn_v1_first = 0x20;

        struct dyn_v1_font {
            int height = 0;
            std::vector<game_glyph> glyphs;
        };

        dyn_v1_font read_dyn_v1(const reader& in, int bits) {
            // A row of every glyph: 8 pixels at `bits` bits are `bits` bytes
            const std::size_t all_rows = static_cast<std::size_t>(bits) * dyn_v1_glyphs;
            in.require(in.size() > 0 && in.size() % all_rows == 0, "the file's", in.size(), "bytes are not rows of",
                       dyn_v1_glyphs, "glyphs 8 pixels wide at", bits, "bits");
            dyn_v1_font font;
            font.height = static_cast<int>(in.size() / all_rows);
            const std::size_t glyph_bytes = static_cast<std::size_t>(bits) * static_cast<std::size_t>(font.height);
            const unsigned all_set = (1u << static_cast<unsigned>(bits)) - 1u;
            for (std::size_t i = 0; i < dyn_v1_glyphs; ++i) {
                game_glyph g;
                g.width = 8;
                g.height = font.height;
                g.pixels = unpack(in, i * glyph_bytes, 8, font.height, bits, bit_order::msb_first);
                for (auto& v : g.pixels) {
                    in.require(v == 0 || v == all_set, "glyph", i, "has the value", static_cast<unsigned>(v),
                               "; only 0 and", all_set, "are used");
                    v = v != 0 ? 1 : 0;
                }
                font.glyphs.push_back(std::move(g));
            }
            return font;
        }

        bitmap_font load_dyn_v1(std::span<const std::uint8_t> data, std::string_view name, int bits) {
            const reader in(data, name);
            auto font = read_dyn_v1(in, bits);
            font_desc desc;
            desc.name = in.format();
            desc.cell_height = font.height;
            return make_font(desc, dyn_v1_first, std::move(font.glyphs));
        }

        // =====================================================================
        // Dynamix v2 / v3: glyphs of one size, 1 bit (v2: Abrams Battle Tank; v3: Die Hard, MechWarrior,
        // A-10 Tank Killer, ...)
        //
        //   u8 width | u8 height | u8 first code | u8 glyphs | rows of ceil(width / 8) bytes
        //
        // v3 wraps it in a chunk: "FNT:" | u32 size of the rest | v2
        // =====================================================================
        constexpr std::string_view dyn_v2_name = "DYN v2";
        constexpr std::string_view dyn_v3_name = "DYN v3";

        struct dyn_v2_layout {
            int width = 0;
            int height = 0;
            char32_t first = 0;
            std::size_t count = 0;
            std::size_t data = 0;
            std::size_t glyph_bytes = 0;
        };

        dyn_v2_layout read_dyn_v2(const reader& in, std::size_t at) {
            in.require(in.size() >= at + 4, "the file is too short for the header");
            dyn_v2_layout layout;
            layout.width = in.u8(at);
            layout.height = in.u8(at + 1);
            // A high bit in the width marks the later versions
            in.require(layout.width < 0x80 && layout.height < 0x80, "the glyphs are", layout.width, "x",
                       layout.height, "; the high bit marks another version");
            in.require(layout.width > 0 && layout.height > 0, "the glyphs are", layout.width, "x", layout.height);
            layout.first = in.u8(at + 2);
            layout.count = in.u8(at + 3);
            in.require(layout.count > 0, "the font has no glyphs");
            in.require(layout.first + layout.count <= 0x100, "the glyphs run past code 255");
            layout.data = at + 4;
            layout.glyph_bytes = packed_row_bytes(layout.width, 1) * static_cast<std::size_t>(layout.height);
            in.require(in.size() - layout.data == layout.glyph_bytes * layout.count, "the glyph data is",
                       in.size() - layout.data, "bytes, not", layout.count, "glyphs of", layout.glyph_bytes);
            return layout;
        }

        dyn_v2_layout read_dyn_v3(const reader& in) {
            in.require(in.size() >= 0x0C, "the file is too short for the header");
            in.require(in.has_tag(0, "FNT:"), "no \"FNT:\" chunk");
            in.require(in.u32(4) == in.size() - 8, "the chunk size,", in.u32(4), ", is not the file's", in.size(),
                       "- 8");
            return read_dyn_v2(in, 8);
        }

        bitmap_font load_dyn_v2v3(const reader& in, const dyn_v2_layout& layout) {
            std::vector<game_glyph> glyphs;
            for (std::size_t i = 0; i < layout.count; ++i) {
                game_glyph g;
                g.width = layout.width;
                g.height = layout.height;
                g.pixels = unpack(in, layout.data + i * layout.glyph_bytes, g.width, g.height, 1, bit_order::msb_first);
                glyphs.push_back(std::move(g));
            }
            font_desc desc;
            desc.name = in.format();
            desc.cell_height = layout.height;
            return make_font(desc, layout.first, std::move(glyphs));
        }

        // =====================================================================
        // Dynamix v4 / v5: glyphs of their own widths, 1 bit (v4: Red Baron, Rise of the Dragon,
        // Heart of China, Willy Beamish, Betrayal at Krondor, The Incredible Machine, ...) or 8 bits
        // (v5: Betrayal at Krondor, Front Page Sports Football), packed
        //
        //   "FNT:" | u32 size of the rest | u8 0xFF (v4) or 0xFD (v5) | u8 width | u8 height
        //   | u8 | u8 first code | u8 glyphs | u16 data size | u8 packing (0 none, 1 RLE, 2 LZW)
        //   | u32 unpacked size | data
        //
        // Data: u16 offsets (from the glyph data) | u8 widths | glyph data (v4: rows of
        // ceil(width / 8) bytes; v5: a byte a pixel)
        //
        // Byte 0x0B is no baseline, though the editor read it as one: ScummVM's Dynamix engine does
        // not read it, and Front Page Sports Football Pro's fonts leave it at 7 where their letters
        // end on other rows (MEDCHISL.FNT: row 10). The baseline comes from the ink.
        // =====================================================================
        constexpr std::string_view dyn_v4_name = "DYN v4";
        constexpr std::string_view dyn_v5_name = "DYN v5";
        constexpr std::size_t dyn_v4_header = 0x15;

        struct dyn_v4_layout {
            int height = 0;
            char32_t first = 0;
            std::vector<std::uint8_t> data; // unpacked
            std::vector<glyph_place> glyphs;
        };

        dyn_v4_layout read_dyn_v4v5(const reader& in, bool v5) {
            in.require(in.size() >= dyn_v4_header, "the file is too short for the header");
            in.require(in.has_tag(0, "FNT:"), "no \"FNT:\" chunk");
            const std::size_t end = std::size_t{in.u32(4)} + 8;
            in.require(end <= in.size(), "the chunk's", end, "bytes run past the end");
            const unsigned marker = v5 ? 0xFDu : 0xFFu;
            in.require(in.u8(8) == marker, "the version byte is", static_cast<unsigned>(in.u8(8)), ", not", marker);

            dyn_v4_layout layout;
            const int width = in.u8(0x09);
            layout.height = in.u8(0x0A);
            layout.first = in.u8(0x0C);
            const std::size_t count = in.u8(0x0D);
            const std::size_t data_size = in.u16(0x0E);
            const unsigned packing = in.u8(0x10);
            in.require(in.u32(0x11) == data_size, "the unpacked size,", in.u32(0x11), ", is not the data size",
                       data_size);
            in.require(count > 0, "the font has no glyphs");
            in.require(layout.first + count <= 0x100, "the glyphs run past code 255");

            const reader packed(in.bytes(dyn_v4_header, end - dyn_v4_header), in.format());
            switch (packing) {
                case 0: {
                    const auto bytes = packed.bytes(0, data_size);
                    layout.data.assign(bytes.begin(), bytes.end());
                    break;
                }
                case 1:
                    layout.data = dynamix_rle_decode(packed, data_size);
                    break;
                case 2:
                    layout.data = dynamix_lzw_decode(packed, data_size);
                    break;
                default:
                    in.require(false, "unknown packing", packing);
            }

            const reader unpacked(layout.data, in.format());
            const std::size_t glyph_data = count * 3;
            in.require(glyph_data <= layout.data.size(), "the offsets and widths run past the data");
            const int bits = v5 ? 8 : 1;
            for (std::size_t i = 0; i < count; ++i) {
                glyph_place place;
                place.offset = glyph_data + unpacked.u16(i * 2);
                place.width = unpacked.u8(count * 2 + i);
                in.require(place.width <= width, "glyph", i, "is", place.width, "wide, more than the font's", width);
                (void)unpacked.bytes(place.offset, packed_row_bytes(place.width, bits)
                                                       * static_cast<std::size_t>(layout.height));
                layout.glyphs.push_back(place);
            }
            return layout;
        }

        bitmap_font load_dyn_v4v5(std::span<const std::uint8_t> data, bool v5) {
            const reader in(data, v5 ? dyn_v5_name : dyn_v4_name);
            const auto layout = read_dyn_v4v5(in, v5);
            const reader unpacked(layout.data, in.format());
            const int bits = v5 ? 8 : 1;
            std::vector<game_glyph> glyphs;
            for (const auto& place : layout.glyphs) {
                game_glyph g;
                g.width = place.width;
                g.height = layout.height;
                g.pixels = unpack(unpacked, place.offset, g.width, g.height, bits, bit_order::msb_first);
                glyphs.push_back(std::move(g));
            }
            font_desc desc;
            desc.name = in.format();
            desc.bits_per_pixel = static_cast<std::uint8_t>(bits);
            desc.cell_height = layout.height;
            return make_font(desc, layout.first, std::move(glyphs));
        }

        // =====================================================================
        // Dynamix v6: glyphs of 1 or 8 bits, of their own widths or the font's (Front Page Sports
        // Football Pro)
        //
        //   "FNT:" | u32 size of the rest | u32 offsets | u32 widths | u32 glyph data (each from 8)
        //   | u8 flags | u8 underline row | u8 first code | u8 glyphs | u8 width | u8 height
        //
        // The flags, as the game draws (the editor read them as an unknown byte):
        //   bit 0  glyphs of their own widths: glyph i is widths[i] (u8) wide, at glyph data +
        //          offsets[i] (u16). Without it, every glyph is the font's width, one after another,
        //          and the offsets and widths are not read.
        //   bit 1  a byte a pixel. Without it, 1 bit: rows of ceil(width / 8) bytes.
        // The game draws its underline on the row in byte 0x15, which the editor read as the
        // baseline; the baseline comes from the ink.
        // =====================================================================
        constexpr std::string_view dyn_v6_name = "DYN v6";
        constexpr unsigned dyn_v6_own_widths = 0x01;
        constexpr unsigned dyn_v6_byte_pixels = 0x02;

        struct dyn_v6_layout {
            int height = 0;
            int bits = 0;
            char32_t first = 0;
            std::vector<glyph_place> glyphs;
        };

        dyn_v6_layout read_dyn_v6(const reader& in) {
            in.require(in.size() >= 0x1A, "the file is too short for the header");
            in.require(in.has_tag(0, "FNT:"), "no \"FNT:\" chunk");
            in.require(in.u32(4) == in.size() - 8, "the chunk size,", in.u32(4), ", is not the file's", in.size(),
                       "- 8");
            const auto block = [&in](std::size_t at, const char* what) {
                const std::size_t offset = std::size_t{in.u32(at)} + 8;
                in.require(offset <= in.size(), "the", what, "start past the end");
                return offset;
            };
            const unsigned flags = in.u8(0x14);
            in.require(flags <= (dyn_v6_own_widths | dyn_v6_byte_pixels), "unknown flags", flags);

            dyn_v6_layout layout;
            layout.bits = (flags & dyn_v6_byte_pixels) != 0 ? 8 : 1;
            layout.first = in.u8(0x16);
            const std::size_t count = in.u8(0x17);
            const int width = in.u8(0x18);
            layout.height = in.u8(0x19);
            in.require(count > 0, "the font has no glyphs");
            in.require(layout.first + count <= 0x100, "the glyphs run past code 255");
            in.require(width > 0 && layout.height > 0, "the font is", width, "x", layout.height);
            const auto glyph_bytes = [&layout](int glyph_width) {
                return packed_row_bytes(glyph_width, layout.bits) * static_cast<std::size_t>(layout.height);
            };

            const std::size_t glyph_data = block(0x10, "glyphs");
            const bool own_widths = (flags & dyn_v6_own_widths) != 0;
            const std::size_t offsets = own_widths ? block(0x08, "offsets") : 0;
            const std::size_t widths = own_widths ? block(0x0C, "widths") : 0;
            for (std::size_t i = 0; i < count; ++i) {
                glyph_place place;
                if (own_widths) {
                    place.offset = glyph_data + in.u16(offsets + i * 2);
                    place.width = in.u8(widths + i);
                    in.require(place.width <= width, "glyph", i, "is", place.width, "wide, more than the font's",
                               width);
                } else {
                    place.offset = glyph_data + i * glyph_bytes(width);
                    place.width = width;
                }
                (void)in.bytes(place.offset, glyph_bytes(place.width));
                layout.glyphs.push_back(place);
            }
            return layout;
        }

        // =====================================================================
        // Dynamix's Space Quest V font: Sierra's font resource in a patch file; glyphs of their own
        // sizes, 1 bit
        //
        //   u8 0x87 | u8 n | n bytes | u16 | u16 glyphs | u16 line height | u16 offsets (from 2 + n)
        //
        // Glyph: u8 width | u8 height | rows of ceil(width / 8) bytes
        // =====================================================================
        constexpr std::string_view dyn_sq5_name = "DYN SQ5";

        struct dyn_sq5_layout {
            int line_height = 0;
            std::vector<std::size_t> glyphs; // where each glyph's width byte is
        };

        dyn_sq5_layout read_dyn_sq5(const reader& in) {
            in.require(in.size() >= 2, "the file is too short for the header");
            in.require(in.u8(0) == 0x87, "not a font resource");
            const std::size_t base = 2 + std::size_t{in.u8(1)};
            in.require(in.size() >= base + 6, "the file is too short for the header");
            const std::size_t count = in.u16(base + 2);
            in.require(count > 0 && count <= 0x100, "the font has", count, "glyphs");
            dyn_sq5_layout layout;
            layout.line_height = static_cast<std::int16_t>(in.u16(base + 4));
            for (std::size_t i = 0; i < count; ++i) {
                const std::size_t at = base + in.u16(base + 6 + i * 2);
                const int width = in.u8(at);
                const int height = in.u8(at + 1);
                (void)in.bytes(at + 2, packed_row_bytes(width, 1) * static_cast<std::size_t>(height));
                layout.glyphs.push_back(at);
            }
            return layout;
        }
    }

    // =========================================================================
    // Entry points
    // =========================================================================

    bool sniff_dyn_v1a(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v1(reader(d, dyn_v1a_name), 2); });
    }

    bitmap_font load_dyn_v1a(std::span<const std::uint8_t> data) {
        return load_dyn_v1(data, dyn_v1a_name, 2);
    }

    bool sniff_dyn_v1b(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v1(reader(d, dyn_v1b_name), 4); });
    }

    bitmap_font load_dyn_v1b(std::span<const std::uint8_t> data) {
        return load_dyn_v1(data, dyn_v1b_name, 4);
    }

    bool sniff_dyn_v2(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v2(reader(d, dyn_v2_name), 0); });
    }

    bitmap_font load_dyn_v2(std::span<const std::uint8_t> data) {
        const reader in(data, dyn_v2_name);
        return load_dyn_v2v3(in, read_dyn_v2(in, 0));
    }

    bool sniff_dyn_v3(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v3(reader(d, dyn_v3_name)); });
    }

    bitmap_font load_dyn_v3(std::span<const std::uint8_t> data) {
        const reader in(data, dyn_v3_name);
        return load_dyn_v2v3(in, read_dyn_v3(in));
    }

    bool sniff_dyn_v4(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v4v5(reader(d, dyn_v4_name), false); });
    }

    bitmap_font load_dyn_v4(std::span<const std::uint8_t> data) {
        return load_dyn_v4v5(data, false);
    }

    bool sniff_dyn_v5(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v4v5(reader(d, dyn_v5_name), true); });
    }

    bitmap_font load_dyn_v5(std::span<const std::uint8_t> data) {
        return load_dyn_v4v5(data, true);
    }

    bool sniff_dyn_v6(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_v6(reader(d, dyn_v6_name)); });
    }

    bitmap_font load_dyn_v6(std::span<const std::uint8_t> data) {
        const reader in(data, dyn_v6_name);
        const auto layout = read_dyn_v6(in);
        std::vector<game_glyph> glyphs;
        for (const auto& place : layout.glyphs) {
            game_glyph g;
            g.width = place.width;
            g.height = layout.height;
            g.pixels = unpack(in, place.offset, g.width, g.height, layout.bits, bit_order::msb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = static_cast<std::uint8_t>(layout.bits);
        desc.cell_height = layout.height;
        return make_font(desc, layout.first, std::move(glyphs));
    }

    bool sniff_dyn_sq5(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dyn_sq5(reader(d, dyn_sq5_name)); });
    }

    bitmap_font load_dyn_sq5(std::span<const std::uint8_t> data) {
        const reader in(data, dyn_sq5_name);
        const auto layout = read_dyn_sq5(in);
        std::vector<game_glyph> glyphs;
        for (const auto at : layout.glyphs) {
            game_glyph g;
            g.width = in.u8(at);
            g.height = in.u8(at + 1);
            g.pixels = unpack(in, at + 2, g.width, g.height, 1, bit_order::msb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        // Sierra's DOS fonts draw code page 437 above 0x7F
        desc.encoding = charset::cp437;
        // The line height is the cell's; taller glyphs make it taller
        desc.cell_height = std::max(0, layout.line_height);
        return make_font(desc, 0, std::move(glyphs));
    }
}
