//
// Created by igor on 06/12/2026.
//
// Westwood Studios fonts, and Intelligent Games' Dune 2000 font (ported from Nyerguds'
// Westwood Font Editor 1.15, WTFPL: FontFileWsV1-V4, FontFileWsBf, FontFileWsBfUni, FontFileD2K;
// Nox's fonts read as Nox reads them, after opennox-lib's noxfont decoder, MIT).
//

#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // =====================================================================
        // WWFont v1: 128 glyphs of 8x8, 1 bit, nothing else (Wargame Construction Set, DragonStrike)
        // =====================================================================
        constexpr std::string_view ww_v1_name = "WWFont v1";
        constexpr std::size_t ww_v1_size = 0x400;

        void check_ww_v1(std::span<const std::uint8_t> data) {
            const reader in(data, ww_v1_name);
            in.require(data.size() == ww_v1_size, "the file is", data.size(), "bytes, not", ww_v1_size);
        }

        // =====================================================================
        // WWFont v2: 128 glyphs of one size, 1 bit, by offset (Eye of the Beholder, BattleTech)
        //
        //   u16 file size - 2 | u16 offsets[128] | u8 height | u8 width | glyph data
        // =====================================================================
        constexpr std::string_view ww_v2_name = "WWFont v2";
        constexpr std::size_t ww_v2_glyphs = 0x80;

        struct ww_v2_layout {
            std::array<std::size_t, ww_v2_glyphs> offsets{};
            int height = 0;
            int width = 0;
        };

        ww_v2_layout read_ww_v2(const reader& in) {
            // The size is a signed 16-bit value
            const auto size = static_cast<std::int16_t>(in.u16(0));
            in.require(size >= 0 && static_cast<std::size_t>(size) + 2 == in.size(), "the size in the header,", size,
                       ", is not the file's", in.size(), "- 2");
            ww_v2_layout layout;
            for (std::size_t i = 0; i < ww_v2_glyphs; ++i) {
                const auto offset = static_cast<std::int16_t>(in.u16(2 + i * 2));
                in.require(offset >= 0, "glyph", i, "has the negative offset", offset);
                layout.offsets[i] = static_cast<std::size_t>(offset);
            }
            // 256 offsets: an extended variant, not this one
            in.require(layout.offsets[0] != 0x204, "the first glyph at 0x204 marks the 256-glyph variant");
            layout.height = in.u8(ww_v2_glyphs * 2 + 2);
            layout.width = in.u8(ww_v2_glyphs * 2 + 3);
            return layout;
        }

        // =====================================================================
        // WWFont v3 / v4: per-glyph width, height and offset from the top; 4-bit (v3: Dune II, C&C,
        // Red Alert, Kyrandia, Lands of Lore) or 8-bit (v4: Tiberian Sun)
        //
        //   u16 file size | u8 format (0 v3, 2 v4) | u8 | u16 | u16 offsets block | u16 widths block
        //   | u16 data block | u16 heights block | u16 | u8 | u8 last glyph (v3) | u8 height | u8 width
        //
        // Offsets are u16 per glyph (v4: from the data block), widths u8, heights u8 offset + u8 height.
        // Tiberian Sun's v4 fonts leave the file size stale (9798 in all of them, whatever their
        // size) and carry leftover bytes after their glyphs, so v4 does not check it.
        // =====================================================================
        constexpr std::string_view ww_v3_name = "WWFont v3";
        constexpr std::string_view ww_v4_name = "WWFont v4";

        struct ww_v3_layout {
            std::size_t count = 0;
            std::size_t offsets_block = 0;
            std::size_t widths_block = 0;
            std::size_t data_block = 0;
            std::size_t heights_block = 0;
            int height = 0;
            bool v4 = false;
        };

        ww_v3_layout read_ww_v3v4(const reader& in, bool v4) {
            in.require(in.size() >= 0x14, "the file is too short for the header");
            const auto format = in.u8(2);
            in.require(format == 0x00 || format == 0x02, "unknown format", static_cast<unsigned>(format));
            in.require((format == 0x02) == v4, "the format byte", static_cast<unsigned>(format), "is the other version's");
            if (!v4) {
                in.require(in.u16(0) == in.size(), "the size in the header,", in.u16(0), ", is not the file's",
                           in.size());
            }

            ww_v3_layout layout;
            layout.v4 = v4;
            layout.offsets_block = in.u16(0x06);
            layout.widths_block = in.u16(0x08);
            layout.data_block = in.u16(0x0A);
            layout.heights_block = in.u16(0x0C);
            if (v4) {
                // The last glyph byte is not filled in: the count is the distance between the two lowest
                // blocks over the size of an entry of the lowest
                std::array<std::size_t, 4> blocks{layout.offsets_block, layout.widths_block, layout.data_block,
                                                  layout.heights_block};
                std::sort(blocks.begin(), blocks.end());
                const std::size_t entry =
                    (blocks[0] == layout.offsets_block || blocks[0] == layout.heights_block) ? 2 : 1;
                layout.count = (blocks[1] - blocks[0]) / entry;
            } else {
                layout.count = static_cast<std::size_t>(in.u8(0x11)) + 1;
            }
            layout.height = in.u8(0x12);
            in.require(layout.count > 0, "the font has no glyphs");
            in.require(layout.offsets_block + layout.count * 2 <= in.size(), "the offsets run past the end");
            in.require(layout.widths_block + layout.count <= in.size(), "the widths run past the end");
            in.require(layout.heights_block + layout.count * 2 <= in.size(), "the heights run past the end");
            for (std::size_t i = 0; i < layout.count; ++i) {
                const int height = in.u8(layout.heights_block + i * 2 + 1);
                in.require(height <= layout.height, "glyph", i, "is", height, "rows high, more than the font's",
                           layout.height);
            }
            if (v4) {
                // In place of the size: every glyph's data lies inside the file
                for (std::size_t i = 0; i < layout.count; ++i) {
                    const std::size_t offset = layout.data_block + in.u16(layout.offsets_block + i * 2);
                    const std::size_t bytes = static_cast<std::size_t>(in.u8(layout.widths_block + i)) *
                                              in.u8(layout.heights_block + i * 2 + 1);
                    in.require(offset + bytes <= in.size(), "glyph", i, "runs past the end");
                }
            }
            return layout;
        }

        bitmap_font load_ww_v3v4(std::span<const std::uint8_t> data, bool v4) {
            const reader in(data, v4 ? ww_v4_name : ww_v3_name);
            const auto layout = read_ww_v3v4(in, v4);
            const int bpp = v4 ? 8 : 4;
            std::vector<game_glyph> glyphs;
            glyphs.reserve(layout.count);
            for (std::size_t i = 0; i < layout.count; ++i) {
                game_glyph g;
                const std::size_t offset = in.u16(layout.offsets_block + i * 2) + (v4 ? layout.data_block : 0);
                g.width = in.u8(layout.widths_block + i);
                g.y_offset = in.u8(layout.heights_block + i * 2);
                g.height = in.u8(layout.heights_block + i * 2 + 1);
                // 4-bit pixels: the first in the low nibble
                g.pixels = unpack(in, offset, g.width, g.height, bpp, bit_order::lsb_first);
                glyphs.push_back(std::move(g));
            }
            font_desc desc;
            desc.name = in.format();
            desc.bits_per_pixel = static_cast<std::uint8_t>(bpp);
            desc.cell_height = layout.height;
            return make_font(desc, 0, std::move(glyphs));
        }

        // =====================================================================
        // WW BitFont: 1-bit glyphs of one height, each with its width. Red Alert 2's editor fonts
        // ("FoNt") cover a range of codes; Nox's ("tNoF", and the short header of its number.fnt)
        // give their codes in ranges (WW BitFont (NoX) below).
        // =====================================================================
        constexpr std::string_view ww_bitfont_name = "WW BitFont (RA2)";
        constexpr std::string_view ww_bitfont_nox_name = "WW BitFont (NoX)";
        constexpr std::string_view ww_bitfont_nox_short_name = "WW BitFont (NoX, short header)";

        struct bitfont_layout {
            std::size_t stride = 0;
            int data_height = 0;
            int height = 0;
            std::size_t symbol_size = 0;
            char32_t first = 0;
            char32_t last = 0;
            std::size_t symbols = 0;
        };

        // Bytes per symbol: its width, then stride * height bytes of rows
        void check_symbol_size(const reader& in, std::size_t stride, std::size_t data_height, std::size_t symbol_size) {
            in.require(stride <= 0xFFFF && data_height <= 0xFFFF, "glyphs of", stride, "bytes by", data_height,
                       "rows are out of range");
            in.require(symbol_size == stride * data_height + 1, "glyph entries of", symbol_size, "bytes do not hold",
                       stride, "bytes by", data_height, "rows");
        }

        constexpr std::size_t bitfont_glyphs = 0x30;

        bitfont_layout read_bitfont(const reader& in) {
            in.require(in.size() >= bitfont_glyphs, "the file is too short for the header");
            in.require(in.has_tag(0, "FoNt"), "no FoNt signature");
            bitfont_layout layout;
            layout.stride = in.u32(0x08);
            layout.data_height = static_cast<int>(std::min<std::uint32_t>(in.u32(0x0C), 0x10000));
            layout.height = static_cast<int>(std::min<std::uint32_t>(in.u32(0x10), 0x10000));
            const auto first = in.u32(0x28);
            const auto last = in.u32(0x2C);
            in.require(first <= 0xFFFF && last <= 0xFFFF, "codes", first, "to", last, "are beyond 16 bits");
            layout.first = first;
            layout.last = last;
            in.require(in.u32(0x14) == 1, "glyphs of", in.u32(0x14), "bits per pixel");
            layout.symbol_size = in.u32(0x18);
            check_symbol_size(in, layout.stride, static_cast<std::size_t>(layout.data_height), layout.symbol_size);
            in.require(layout.first <= layout.last, "the first code", static_cast<std::uint32_t>(layout.first),
                       "is after the last", static_cast<std::uint32_t>(layout.last));
            layout.symbols = layout.last - layout.first + 1;
            in.require(bitfont_glyphs + layout.symbols * layout.symbol_size <= in.size(), "the file is too short for",
                       layout.symbols, "glyphs");
            return layout;
        }

        // A BitFont glyph: its width byte, then rows of `stride` bytes, cut or padded to the font's height
        game_glyph read_bitfont_glyph(const reader& in, std::size_t offset, std::size_t stride, int data_height,
                                      int height) {
            game_glyph g;
            g.width = in.u8(offset);
            in.require(packed_row_bytes(g.width, 1) <= stride, "a glyph", g.width, "pixels wide does not fit rows of",
                       stride, "bytes");
            auto pixels = unpack(in, offset + 1, g.width, data_height, 1, bit_order::msb_first, stride);
            pixels.resize(static_cast<std::size_t>(g.width) * static_cast<std::size_t>(height), 0);
            g.height = height;
            g.pixels = std::move(pixels);
            return g;
        }

        bitmap_font load_bitfont(std::span<const std::uint8_t> data) {
            const reader in(data, ww_bitfont_name);
            const auto layout = read_bitfont(in);
            std::vector<game_glyph> glyphs;
            glyphs.reserve(layout.symbols);
            for (std::size_t i = 0; i < layout.symbols; ++i) {
                glyphs.push_back(read_bitfont_glyph(in, bitfont_glyphs + i * layout.symbol_size, layout.stride,
                                                    layout.data_height, layout.height));
            }
            font_desc desc;
            desc.name = in.format();
            desc.cell_height = layout.height;
            desc.gap = 1;
            // 16-bit codes past a byte are the code points of Windows' wide characters
            desc.encoding = layout.last > 0xFF ? charset::unicode : charset::latin1;
            return make_font(desc, layout.first, std::move(glyphs));
        }

        // =====================================================================
        // WW BitFont (NoX): Nox's fonts, read as Nox reads them (opennox-lib's noxfont decoder).
        // The editor read the u32 at 0x14 as bits per pixel, and one range from glyph 0.
        //
        //   "tNoF" | u32 | u32 | u32 stride | u32 height | u32 ranges | u32 glyph size | ranges
        //   | glyphs
        //
        // The short header (number.fnt; no signature) holds up to 8 ranges in fixed slots:
        //
        //   u16 | u16 stride | u16 height | u16 ranges | range slots [8] | u32 glyph size | glyphs
        //
        // A range: u32 the glyph of its first code | u16 first code | u16 last code. The file holds
        // as many glyphs as its ranges have codes; a code in two ranges shows the first's glyph. A
        // glyph: its width, then `height` rows of `stride` bytes.
        // =====================================================================
        constexpr std::size_t nox_range_size = 8;
        constexpr std::size_t nox_ranges = 0x1C;
        constexpr std::size_t nox_short_ranges = 0x08;
        constexpr std::size_t nox_short_slots = 8;
        constexpr std::size_t nox_short_glyphs = nox_short_ranges + nox_short_slots * nox_range_size + 4;

        struct nox_range {
            std::size_t glyph = 0; // the first code's
            char32_t first = 0;
            char32_t last = 0;
        };

        struct nox_layout {
            std::size_t stride = 0;
            int height = 0;
            std::size_t symbol_size = 0;
            std::size_t glyph_data = 0;
            std::size_t glyphs = 0; // as many as the ranges have codes
            std::vector<nox_range> ranges;
        };

        void read_nox_ranges(const reader& in, nox_layout& layout, std::size_t at, std::size_t count) {
            in.require(count > 0, "no ranges of codes");
            for (std::size_t i = 0; i < count; ++i) {
                const std::size_t entry = at + i * nox_range_size;
                nox_range r;
                r.glyph = in.u32(entry);
                r.first = in.u16(entry + 4);
                r.last = in.u16(entry + 6);
                in.require(r.first <= r.last, "range", i, "starts at code", static_cast<std::uint32_t>(r.first),
                           "after its last,", static_cast<std::uint32_t>(r.last));
                layout.glyphs += r.last - r.first + 1;
                layout.ranges.push_back(r);
            }
            for (std::size_t i = 0; i < count; ++i) {
                const auto& r = layout.ranges[i];
                in.require(r.glyph <= layout.glyphs && r.last - r.first + 1 <= layout.glyphs - r.glyph, "range", i,
                           "shows glyphs past the", layout.glyphs, "the file holds");
            }
            layout.glyph_data = at + count * nox_range_size;
        }

        void check_nox_glyphs(const reader& in, const nox_layout& layout) {
            in.require(layout.glyph_data <= in.size()
                           && layout.glyphs <= (in.size() - layout.glyph_data) / layout.symbol_size,
                       "the file is too short for", layout.glyphs, "glyphs");
        }

        nox_layout read_nox(const reader& in) {
            in.require(in.size() >= nox_ranges, "the file is too short for the header");
            in.require(in.has_tag(0, "tNoF"), "no tNoF signature");
            nox_layout layout;
            layout.stride = in.u32(0x0C);
            layout.height = static_cast<int>(std::min<std::uint32_t>(in.u32(0x10), 0x10000));
            const std::size_t count = in.u32(0x14);
            layout.symbol_size = in.u32(0x18);
            check_symbol_size(in, layout.stride, static_cast<std::size_t>(layout.height), layout.symbol_size);
            in.require(count <= (in.size() - nox_ranges) / nox_range_size, "the file is too short for", count,
                       "ranges");
            read_nox_ranges(in, layout, nox_ranges, count);
            check_nox_glyphs(in, layout);
            return layout;
        }

        nox_layout read_nox_short(const reader& in) {
            in.require(in.size() >= nox_short_glyphs, "the file is too short for the header");
            nox_layout layout;
            layout.stride = in.u16(0x02);
            layout.height = in.u16(0x04);
            const std::size_t count = in.u16(0x06);
            in.require(count <= nox_short_slots, count, "ranges do not fit the header's", nox_short_slots, "slots");
            layout.symbol_size = in.u32(nox_short_glyphs - 4);
            check_symbol_size(in, layout.stride, static_cast<std::size_t>(layout.height), layout.symbol_size);
            read_nox_ranges(in, layout, nox_short_ranges, count);
            layout.glyph_data = nox_short_glyphs;
            check_nox_glyphs(in, layout);
            // Without a signature, the file holds its glyphs and nothing else
            const std::size_t size = layout.glyph_data + layout.glyphs * layout.symbol_size;
            in.require(in.size() == size, "the file is", in.size(), "bytes, not the", size, "its glyphs take");
            return layout;
        }

        bitmap_font load_nox(const reader& in, const nox_layout& layout) {
            std::vector<game_glyph> glyphs;
            std::vector<std::optional<std::uint32_t>> loaded(layout.glyphs); // a glyph's index in `glyphs`
            std::vector<bool> shown(0x10000, false);
            std::vector<code_glyph> codes;
            for (const auto& r : layout.ranges) {
                for (char32_t c = r.first; c <= r.last; ++c) {
                    if (shown[c]) {
                        continue; // an earlier range's
                    }
                    shown[c] = true;
                    const std::size_t entry = r.glyph + (c - r.first);
                    auto& index = loaded[entry];
                    if (!index) {
                        index = static_cast<std::uint32_t>(glyphs.size());
                        glyphs.push_back(read_bitfont_glyph(in, layout.glyph_data + entry * layout.symbol_size,
                                                            layout.stride, layout.height, layout.height));
                    }
                    codes.push_back({c, *index});
                }
            }
            std::sort(codes.begin(), codes.end(), [](const code_glyph& a, const code_glyph& b) { return a.code < b.code; });
            font_desc desc;
            desc.name = in.format();
            desc.cell_height = layout.height;
            desc.gap = 1;
            // Nox's codes are UTF-16
            desc.encoding = codes.back().code > 0xFF ? charset::unicode : charset::latin1;
            // Glyph i showing code first + i (Nox's own fonts: one range from glyph 0) is a range of codes
            const char32_t first = codes.front().code;
            const bool in_order = glyphs.size() == codes.size()
                                  && std::all_of(codes.begin(), codes.end(),
                                                 [first](const code_glyph& e) { return e.code - first == e.glyph; });
            if (in_order) {
                return make_font(desc, first, std::move(glyphs));
            }
            return make_font(desc, std::move(codes), std::move(glyphs));
        }

        // =====================================================================
        // WW Unicode BitFont (Red Alert 2: "fonT"): the BitFont's glyphs, and a table mapping every
        // 16-bit code point to one of them (or none); equal glyphs are stored once.
        //
        //   "fonT" | u32 | u32 stride | u32 data height | u32 height | u32 glyphs | u32 entry size
        //   | u16 glyph + 1 [65536] | entries
        // =====================================================================
        constexpr std::string_view ww_unicode_name = "WW BitFont (Unicode)";
        constexpr std::size_t unicode_table = 0x1C;
        constexpr std::size_t unicode_codes = 0x10000;
        constexpr std::size_t unicode_entries = unicode_table + unicode_codes * 2;

        struct unicode_layout {
            std::size_t stride = 0;
            int data_height = 0;
            int height = 0;
            std::size_t symbol_size = 0;
            std::size_t used = 0; // entries up to the highest the table refers to
        };

        unicode_layout read_unicode(const reader& in) {
            in.require(in.size() >= unicode_table, "the file is too short for the header");
            in.require(in.has_tag(0, "fonT"), "no fonT signature");
            unicode_layout layout;
            layout.stride = in.u32(0x08);
            layout.data_height = static_cast<int>(std::min<std::uint32_t>(in.u32(0x0C), 0x10000));
            layout.height = static_cast<int>(std::min<std::uint32_t>(in.u32(0x10), 0x10000));
            const std::size_t count = in.u32(0x14);
            layout.symbol_size = in.u32(0x18);
            check_symbol_size(in, layout.stride, static_cast<std::size_t>(layout.data_height), layout.symbol_size);
            in.require(in.size() > unicode_entries, "the file is too short for the code table");
            for (std::size_t cp = 0; cp < unicode_codes; ++cp) {
                const std::size_t entry = in.u16(unicode_table + cp * 2);
                in.require(entry <= count, "code point", cp, "shows glyph", entry, "of", count);
                layout.used = std::max(layout.used, entry);
            }
            in.require(layout.used > 0, "no code point has a glyph");
            in.require(unicode_entries + layout.used * layout.symbol_size <= in.size(), "the file is too short for",
                       layout.used, "glyphs");
            return layout;
        }

        // =====================================================================
        // IG D2K (Dune 2000): 8-bit glyphs, each with its u32 width and height, stored from a first
        // code onwards (wrapping past 255) until the one before it, the space, which is a width only.
        //
        //   u8 1 | u8 space width | u8 first code | u8 gap | u8 height | u8 0[3] | ... | at 0x408 glyphs
        // =====================================================================
        constexpr std::string_view d2k_name = "IG D2K";
        constexpr std::size_t d2k_glyphs = 0x408;

        struct d2k_glyph_place {
            std::size_t offset = 0; // of the pixels
            std::uint32_t width = 0;
            std::uint32_t height = 0;
        };

        struct d2k_layout {
            int space_width = 0;
            std::uint8_t first = 0;
            int gap = 0;
            int height = 0;
            std::array<std::optional<d2k_glyph_place>, 256> glyphs{};
        };

        d2k_layout read_d2k(const reader& in) {
            in.require(in.size() >= 0x410, "the file is too short for the header");
            in.require(in.u8(0) == 1 && in.u8(5) == 0 && in.u8(6) == 0 && in.u8(7) == 0, "bad header");
            d2k_layout layout;
            layout.space_width = in.u8(1);
            layout.first = in.u8(2);
            layout.gap = in.u8(3);
            layout.height = in.u8(4);
            const auto space = static_cast<std::uint8_t>(layout.first - 1);
            std::size_t offset = d2k_glyphs;
            // Each glyph's 8-byte header; the space's empty entry closes the list
            for (auto code = layout.first; offset + 8 < in.size() && code != space; ++code) {
                d2k_glyph_place place;
                place.width = in.u32(offset);
                place.height = in.u32(offset + 4);
                in.require(place.width <= 0xFFFF && place.height <= 0xFFFF, "glyph", static_cast<unsigned>(code), "is",
                           place.width, "x", place.height);
                place.offset = offset + 8;
                const std::size_t bytes = static_cast<std::size_t>(place.width) * place.height;
                in.require(place.offset + bytes <= in.size(), "glyph", static_cast<unsigned>(code),
                           "runs past the end");
                layout.glyphs[code] = place;
                offset = place.offset + bytes;
            }
            return layout;
        }
    }

    // =========================================================================
    // Entry points
    // =========================================================================

    bool sniff_ww_v1(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, check_ww_v1);
    }

    bitmap_font load_ww_v1(std::span<const std::uint8_t> data) {
        check_ww_v1(data);
        const reader in(data, ww_v1_name);
        std::vector<game_glyph> glyphs;
        for (std::size_t offset = 0; offset < ww_v1_size; offset += 8) {
            game_glyph g;
            g.width = 8;
            g.height = 8;
            g.pixels = unpack(in, offset, 8, 8, 1, bit_order::msb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = 8;
        return make_font(desc, 0, std::move(glyphs));
    }

    bool sniff_ww_v2(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_ww_v2(reader(d, ww_v2_name)); });
    }

    bitmap_font load_ww_v2(std::span<const std::uint8_t> data) {
        const reader in(data, ww_v2_name);
        const auto layout = read_ww_v2(in);
        std::vector<game_glyph> glyphs;
        for (const auto offset : layout.offsets) {
            game_glyph g;
            g.width = layout.width;
            g.height = layout.height;
            g.pixels = unpack(in, offset, g.width, g.height, 1, bit_order::msb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = layout.height;
        return make_font(desc, 0, std::move(glyphs));
    }

    bool sniff_ww_v3(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_ww_v3v4(reader(d, ww_v3_name), false); });
    }

    bitmap_font load_ww_v3(std::span<const std::uint8_t> data) {
        return load_ww_v3v4(data, false);
    }

    bool sniff_ww_v4(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_ww_v3v4(reader(d, ww_v4_name), true); });
    }

    bitmap_font load_ww_v4(std::span<const std::uint8_t> data) {
        return load_ww_v3v4(data, true);
    }

    bool sniff_ww_bitfont(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_bitfont(reader(d, ww_bitfont_name)); });
    }

    bitmap_font load_ww_bitfont(std::span<const std::uint8_t> data) {
        return load_bitfont(data);
    }

    bool sniff_ww_bitfont_nox(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_nox(reader(d, ww_bitfont_nox_name)); });
    }

    bitmap_font load_ww_bitfont_nox(std::span<const std::uint8_t> data) {
        const reader in(data, ww_bitfont_nox_name);
        return load_nox(in, read_nox(in));
    }

    bool sniff_ww_bitfont_nox_short(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) {
            (void)read_nox_short(reader(d, ww_bitfont_nox_short_name));
        });
    }

    bitmap_font load_ww_bitfont_nox_short(std::span<const std::uint8_t> data) {
        const reader in(data, ww_bitfont_nox_short_name);
        return load_nox(in, read_nox_short(in));
    }

    bool sniff_ww_bitfont_unicode(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_unicode(reader(d, ww_unicode_name)); });
    }

    bitmap_font load_ww_bitfont_unicode(std::span<const std::uint8_t> data) {
        const reader in(data, ww_unicode_name);
        const auto layout = read_unicode(in);
        // Entry e (1-based in the table) becomes glyph index glyph_of[e - 1], in entry order
        std::vector<std::uint32_t> glyph_of(layout.used, 0);
        std::vector<bool> referenced(layout.used, false);
        for (std::size_t cp = 0; cp < unicode_codes; ++cp) {
            if (const std::size_t entry = in.u16(unicode_table + cp * 2); entry > 0) {
                referenced[entry - 1] = true;
            }
        }
        std::vector<game_glyph> glyphs;
        for (std::size_t e = 0; e < layout.used; ++e) {
            if (referenced[e]) {
                glyph_of[e] = static_cast<std::uint32_t>(glyphs.size());
                glyphs.push_back(read_bitfont_glyph(in, unicode_entries + e * layout.symbol_size, layout.stride,
                                                    layout.data_height, layout.height));
            }
        }
        std::vector<code_glyph> codes;
        for (std::size_t cp = 0; cp < unicode_codes; ++cp) {
            if (const std::size_t entry = in.u16(unicode_table + cp * 2); entry > 0) {
                codes.push_back({static_cast<char32_t>(cp), glyph_of[entry - 1]});
            }
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = layout.height;
        desc.gap = 1;
        desc.encoding = charset::unicode;
        return make_font(desc, std::move(codes), std::move(glyphs));
    }

    bool sniff_d2k(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_d2k(reader(d, d2k_name)); });
    }

    bitmap_font load_d2k(std::span<const std::uint8_t> data) {
        const reader in(data, d2k_name);
        const auto layout = read_d2k(in);
        std::vector<game_glyph> glyphs(256);
        glyphs[static_cast<std::uint8_t>(layout.first - 1)] = game_glyph::blank(layout.space_width);
        for (std::size_t code = 0; code < glyphs.size(); ++code) {
            if (const auto& place = layout.glyphs[code]) {
                auto& g = glyphs[code];
                g.width = static_cast<int>(place->width);
                g.height = static_cast<int>(place->height);
                g.pixels = unpack(in, place->offset, g.width, g.height, 8, bit_order::msb_first);
            }
        }
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = 8;
        desc.cell_height = layout.height;
        desc.gap = layout.gap;
        return make_font(desc, 0, std::move(glyphs));
    }
}
