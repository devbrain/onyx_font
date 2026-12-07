//
// Created by igor on 06/12/2026.
//
// Writers for the game font formats: C++ ports of the SaveFont routines of Nyerguds' Westwood
// Font Editor 1.15 (WTFPL), so the loaders read files laid out as that editor writes them.
// Test code only: the writers take symbols as WWFontEditor holds them (width x height palette
// indices, y_offset rows below the cell top).
//

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

namespace onyx_font::test::game {

    struct symbol {
        int width = 0;
        int height = 0;
        int y_offset = 0;
        std::vector<std::uint8_t> pixels; // width * height values, row by row

        [[nodiscard]] std::uint8_t at(int x, int y) const {
            return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
        }
    };

    /// A symbol with a pattern of values 1..top and transparent pixels, its ink touching its last row
    inline symbol make_symbol(int width, int height, int y_offset, unsigned top, unsigned seed,
                              std::uint8_t transparent = 0) {
        symbol s;
        s.width = width;
        s.height = height;
        s.y_offset = y_offset;
        s.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), transparent);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const unsigned v = (static_cast<unsigned>(x) * 5u + static_cast<unsigned>(y) * 3u + seed) % (top + 2u);
                // value top+1 stands for transparent, so about one pixel in top+2 is left clear
                auto& p = s.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width)
                                   + static_cast<std::size_t>(x)];
                p = v == top + 1u ? transparent : static_cast<std::uint8_t>(v == transparent ? (v + 1u) % (top + 1u) : v);
                if (p == transparent && y == height - 1 && x == 0) {
                    p = static_cast<std::uint8_t>(transparent == 1 ? 2 : 1); // ink on the last row
                }
            }
        }
        return s;
    }

    /// ImageUtils.ConvertFrom8Bit: values to packed rows of the least stride
    inline std::vector<std::uint8_t> from_8bit(const std::vector<std::uint8_t>& values, int width, int height, int bpp,
                                               bool big_endian) {
        const int parts = 8 / bpp;
        const int stride = (width * bpp + 7) / 8;
        const unsigned mask = (1u << bpp) - 1u;
        std::vector<std::uint8_t> out(static_cast<std::size_t>(stride) * static_cast<std::size_t>(height), 0);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int shift = (x % parts) * bpp;
                if (big_endian) {
                    shift = 8 - shift - bpp;
                }
                out[static_cast<std::size_t>(y * stride + x / parts)] |= static_cast<std::uint8_t>(
                    (values[static_cast<std::size_t>(y * width + x)] & mask) << shift);
            }
        }
        return out;
    }

    inline void put_u16(std::vector<std::uint8_t>& out, std::size_t at, unsigned v) {
        out[at] = static_cast<std::uint8_t>(v & 0xFFu);
        out[at + 1] = static_cast<std::uint8_t>((v >> 8) & 0xFFu);
    }

    inline void put_u32(std::vector<std::uint8_t>& out, std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            out[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu);
        }
    }

    inline void put_tag(std::vector<std::uint8_t>& out, std::size_t at, std::string_view tag) {
        std::copy(tag.begin(), tag.end(), out.begin() + static_cast<std::ptrdiff_t>(at));
    }

    /// ImageUtils.OptimizeYHeight (bottom trimmed too): transparent rows above become offset, below go
    inline void optimize_y(symbol& s, std::uint8_t transparent, int max_offset) {
        if (s.height == 0) {
            return;
        }
        if (s.width == 0) {
            s.height = 0;
            s.y_offset = 0;
            s.pixels.clear();
            return;
        }
        const auto clear_row = [&](int y) {
            for (int x = 0; x < s.width; ++x) {
                if (s.at(x, y) != transparent) {
                    return false;
                }
            }
            return true;
        };
        const int trim_max = max_offset != 0 ? std::min(max_offset - s.y_offset, s.height) : s.height;
        int top = 0;
        while (top < trim_max && clear_row(top)) {
            ++top;
        }
        int bottom = s.height;
        while (bottom > top && clear_row(bottom - 1)) {
            --bottom;
        }
        if (top == s.height) {
            s.height = 0;
            s.y_offset = 0;
            s.pixels.clear();
            return;
        }
        const auto w = static_cast<std::size_t>(s.width);
        s.pixels = std::vector<std::uint8_t>(s.pixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(top) * w),
                                             s.pixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(bottom) * w));
        s.height = bottom - top;
        s.y_offset = s.height == 0 ? 0 : s.y_offset + top;
    }

    /// FontFile.CreateImageIndex (optimised): offsets of the images, equal ones sharing, empty ones 0
    inline std::vector<std::size_t> image_index(std::vector<std::vector<std::uint8_t>>& images, std::size_t& offset,
                                                bool null_for_empty, bool optimise) {
        std::vector<std::size_t> offsets(images.size(), 0);
        for (std::size_t i = 0; i < images.size(); ++i) {
            std::size_t same = i;
            if (optimise) {
                same = static_cast<std::size_t>(std::find(images.begin(), images.end(), images[i]) - images.begin());
            }
            if (null_for_empty && images[i].empty()) {
                offsets[i] = 0;
            } else if (same == i) {
                offsets[i] = offset;
                offset += images[i].size();
            } else {
                offsets[i] = offsets[same];
                images[i].clear();
            }
        }
        return offsets;
    }

    /// FontFileWsV1.SaveFont: 128 symbols of 8x8
    inline std::vector<std::uint8_t> write_ww_v1(const std::vector<symbol>& symbols) {
        std::vector<std::uint8_t> out(0x400, 0);
        for (std::size_t i = 0; i < std::min<std::size_t>(128, symbols.size()); ++i) {
            const auto bits = from_8bit(symbols[i].pixels, 8, 8, 1, true);
            std::copy(bits.begin(), bits.end(), out.begin() + static_cast<std::ptrdiff_t>(i * 8));
        }
        return out;
    }

    /// FontFileWsV2.SaveFont: 128 symbols of width x height
    inline std::vector<std::uint8_t> write_ww_v2(const std::vector<symbol>& symbols, int width, int height,
                                                 bool optimise) {
        std::vector<std::vector<std::uint8_t>> images;
        for (std::size_t i = 0; i < 128; ++i) {
            images.push_back(from_8bit(symbols[i].pixels, width, height, 1, true));
        }
        const std::size_t after_index = 128 * 2;
        std::size_t data_offset = after_index + 4;
        const std::size_t first_data = data_offset;
        const auto offsets = image_index(images, data_offset, false, optimise);
        std::vector<std::uint8_t> out(data_offset, 0);
        put_u16(out, 0, static_cast<unsigned>(data_offset - 2));
        for (std::size_t i = 0; i < 128; ++i) {
            put_u16(out, 2 + i * 2, static_cast<unsigned>(offsets[i]));
        }
        out[after_index + 2] = static_cast<std::uint8_t>(height);
        out[after_index + 3] = static_cast<std::uint8_t>(width);
        std::size_t at = first_data;
        for (const auto& image : images) {
            std::copy(image.begin(), image.end(), out.begin() + static_cast<std::ptrdiff_t>(at));
            at += image.size();
        }
        return out;
    }

    /// FontFileWsV3.SaveV3V4Font: v3 4-bit, v4 8-bit; symbols are trimmed to their ink rows first
    inline std::vector<std::uint8_t> write_ww_v3v4(std::vector<symbol> symbols, int font_height, int font_width,
                                                   bool v4) {
        const std::size_t n = symbols.size();
        const int bpp = v4 ? 8 : 4;
        std::vector<std::vector<std::uint8_t>> images;
        for (auto& s : symbols) {
            optimize_y(s, 0, 0xFF);
            images.push_back(bpp < 8 ? from_8bit(s.pixels, s.width, s.height, bpp, false) : s.pixels);
        }
        const std::size_t offsets_at = 0x14;
        const std::size_t widths_at = offsets_at + n * 2;
        std::size_t heights_at = v4 ? widths_at + n : 0;
        const std::size_t data_at = v4 ? heights_at + n * 2 : widths_at + n;
        std::size_t offset = v4 ? 0 : data_at;
        const auto offsets = image_index(images, offset, true, true);
        if (!v4) {
            heights_at = offset;
        }
        const std::size_t length = v4 ? offset + data_at : heights_at + n * 2;
        REQUIRE(length <= 0xFFFF);
        std::vector<std::uint8_t> out(length, 0);
        put_u16(out, 0, static_cast<unsigned>(length));
        out[0x02] = v4 ? 0x02 : 0x00;
        out[0x03] = v4 ? 0 : 5;
        out[0x04] = 0x0e;
        put_u16(out, 0x06, static_cast<unsigned>(offsets_at));
        put_u16(out, 0x08, static_cast<unsigned>(widths_at));
        put_u16(out, 0x0A, static_cast<unsigned>(data_at));
        put_u16(out, 0x0C, static_cast<unsigned>(heights_at));
        put_u16(out, 0x0E, v4 ? 0 : 0x1012);
        out[0x11] = v4 ? 0 : static_cast<std::uint8_t>(n - 1);
        out[0x12] = static_cast<std::uint8_t>(font_height);
        out[0x13] = static_cast<std::uint8_t>(font_width);
        std::size_t at = data_at;
        for (std::size_t i = 0; i < n; ++i) {
            put_u16(out, offsets_at + i * 2, static_cast<unsigned>(offsets[i]));
            out[widths_at + i] = static_cast<std::uint8_t>(symbols[i].width);
            out[heights_at + i * 2] = static_cast<std::uint8_t>(symbols[i].y_offset);
            out[heights_at + i * 2 + 1] = static_cast<std::uint8_t>(symbols[i].height);
            std::copy(images[i].begin(), images[i].end(), out.begin() + static_cast<std::ptrdiff_t>(at));
            at += images[i].size();
        }
        return out;
    }

    // 1-bit rows of a symbol, cut or padded to `height` rows, each row `stride` bytes
    inline std::vector<std::uint8_t> bit_rows(const symbol& s, int height, std::size_t stride) {
        auto values = s.pixels;
        values.resize(static_cast<std::size_t>(s.width) * static_cast<std::size_t>(height), 0);
        const auto packed = from_8bit(values, s.width, height, 1, true);
        const std::size_t own = static_cast<std::size_t>((s.width + 7) / 8);
        std::vector<std::uint8_t> out(stride * static_cast<std::size_t>(height), 0);
        for (int y = 0; y < height; ++y) {
            std::copy_n(packed.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * own),
                        std::min(own, stride), out.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * stride));
        }
        return out;
    }

    // The rows a symbol's ink takes, from its top (OptimizeYHeight without adjusting the buffer)
    inline int ink_rows(const symbol& s, int font_height) {
        symbol t = s;
        optimize_y(t, 0, font_height);
        return t.height == 0 ? 0 : t.height + t.y_offset;
    }

    /// FontFileWsBf.SaveFont: symbols by code from 0, each font_height rows, y offset 0.
    /// (The editor leaves the last symbol out when sizing the rows; this writer counts it.)
    inline std::vector<std::uint8_t> write_bitfont(const std::vector<symbol>& symbols, int font_height, bool nox) {
        std::size_t start = 0;
        while (start < symbols.size() && symbols[start].width == 0) {
            ++start;
        }
        std::size_t end = symbols.size() - 1;
        while (end > start && symbols[end].width == 0) {
            --end;
        }
        const std::size_t count = end - start + 1;
        int data_height = 0;
        int data_width = 0;
        for (std::size_t i = start; i <= end; ++i) {
            if (symbols[i].width == 0) {
                continue;
            }
            data_width = std::max(data_width, symbols[i].width);
            data_height = std::max(data_height, ink_rows(symbols[i], font_height));
        }
        if (nox) {
            data_height = font_height;
        }
        const auto stride = static_cast<std::size_t>((data_width + 7) / 8);
        const std::size_t image = stride * static_cast<std::size_t>(data_height);
        const std::size_t entry = image + 1;
        std::size_t at = nox ? 0x24 : 0x30;
        std::vector<std::uint8_t> out(at + count * entry, 0);
        if (!nox) {
            put_tag(out, 0, "FoNt");
            put_u32(out, 0x04, static_cast<std::uint32_t>(data_width));
            put_u32(out, 0x08, static_cast<std::uint32_t>(stride));
            put_u32(out, 0x0C, static_cast<std::uint32_t>(data_height));
            put_u32(out, 0x10, static_cast<std::uint32_t>(font_height));
            put_u32(out, 0x14, 1);
            put_u32(out, 0x18, static_cast<std::uint32_t>(entry));
            put_u32(out, 0x1C, 0x24);
            put_u32(out, 0x20, 0x30);
            put_u32(out, 0x28, static_cast<std::uint32_t>(start));
            put_u32(out, 0x2C, static_cast<std::uint32_t>(end));
        } else {
            put_tag(out, 0, "tNoF");
            put_u32(out, 0x04, 1);
            put_u32(out, 0x08, static_cast<std::uint32_t>(data_width));
            put_u32(out, 0x0C, static_cast<std::uint32_t>(stride));
            put_u32(out, 0x10, static_cast<std::uint32_t>(font_height));
            put_u32(out, 0x14, 1);
            put_u32(out, 0x18, static_cast<std::uint32_t>(entry));
            put_u16(out, 0x20, static_cast<unsigned>(start));
            put_u16(out, 0x22, static_cast<unsigned>(end));
        }
        for (std::size_t i = start; i <= end; ++i) {
            out[at++] = static_cast<std::uint8_t>(symbols[i].width);
            const auto rows = bit_rows(symbols[i], data_height, stride);
            std::copy(rows.begin(), rows.end(), out.begin() + static_cast<std::ptrdiff_t>(at));
            at += image;
        }
        return out;
    }

    /// A range of a Nox font's codes, shown by the glyphs from `glyph` on
    struct nox_range {
        std::uint32_t glyph = 0;
        unsigned first = 0;
        unsigned last = 0;
    };

    /// A Nox font as opennox-lib's Font.Encode writes it: the "tNoF" header and its ranges, or the
    /// short header's 76 bytes with the ranges in its 8 slots; then each glyph: its width and
    /// `height` rows of the stride the widest glyph needs
    inline std::vector<std::uint8_t> write_nox(const std::vector<nox_range>& ranges, const std::vector<symbol>& glyphs,
                                               int height, bool short_header) {
        int data_width = 0;
        for (const auto& g : glyphs) {
            data_width = std::max(data_width, g.width);
        }
        const auto stride = static_cast<std::size_t>((data_width + 7) / 8);
        const std::size_t entry = stride * static_cast<std::size_t>(height) + 1;
        std::size_t at = 0;
        std::vector<std::uint8_t> out;
        if (short_header) {
            REQUIRE(ranges.size() <= 8);
            out.assign(76, 0);
            put_u16(out, 0x00, static_cast<unsigned>(data_width));
            put_u16(out, 0x02, static_cast<unsigned>(stride));
            put_u16(out, 0x04, static_cast<unsigned>(height));
            put_u16(out, 0x06, static_cast<unsigned>(ranges.size()));
            put_u32(out, 0x48, static_cast<std::uint32_t>(entry));
            at = 0x08;
        } else {
            out.assign(0x1C + ranges.size() * 8, 0);
            put_tag(out, 0, "tNoF");
            put_u32(out, 0x04, 1);
            put_u32(out, 0x08, static_cast<std::uint32_t>(data_width));
            put_u32(out, 0x0C, static_cast<std::uint32_t>(stride));
            put_u32(out, 0x10, static_cast<std::uint32_t>(height));
            put_u32(out, 0x14, static_cast<std::uint32_t>(ranges.size()));
            put_u32(out, 0x18, static_cast<std::uint32_t>(entry));
            at = 0x1C;
        }
        for (const auto& r : ranges) {
            put_u32(out, at, r.glyph);
            put_u16(out, at + 4, r.first);
            put_u16(out, at + 6, r.last);
            at += 8;
        }
        for (const auto& g : glyphs) {
            out.push_back(static_cast<std::uint8_t>(g.width));
            const auto rows = bit_rows(g, height, stride);
            out.insert(out.end(), rows.begin(), rows.end());
        }
        return out;
    }

    /// FontFileWsBfUni.SaveFont: symbols by code point (absent: none), equal ones stored once
    inline std::vector<std::uint8_t> write_bitfont_unicode(const std::vector<std::optional<symbol>>& by_code_point,
                                                           int font_height, std::uint32_t space_width = 0x14) {
        int data_height = 0;
        int data_width = 0;
        for (const auto& s : by_code_point) {
            if (s && s->width > 0) {
                data_width = std::max(data_width, s->width);
                data_height = std::max(data_height, ink_rows(*s, font_height));
            }
        }
        const auto stride = static_cast<std::size_t>((data_width + 7) / 8);
        const std::size_t image = stride * static_cast<std::size_t>(data_height);
        const std::size_t entry = image + 1;
        std::vector<std::vector<std::uint8_t>> entries; // unique, in order
        std::vector<std::uint8_t> index(0x20000, 0);
        for (std::size_t cp = 0; cp < by_code_point.size(); ++cp) {
            const auto& s = by_code_point[cp];
            if (!s || s->width == 0) {
                continue;
            }
            std::vector<std::uint8_t> bin(entry, 0);
            bin[0] = static_cast<std::uint8_t>(s->width);
            const auto rows = bit_rows(*s, data_height, stride);
            std::copy(rows.begin(), rows.end(), bin.begin() + 1);
            auto it = std::find(entries.begin(), entries.end(), bin);
            if (it == entries.end()) {
                entries.push_back(bin);
                it = entries.end() - 1;
            }
            put_u16(index, cp * 2, static_cast<unsigned>(it - entries.begin() + 1));
        }
        std::vector<std::uint8_t> out(0x1C + index.size() + entries.size() * entry, 0);
        put_tag(out, 0, "fonT");
        put_u32(out, 0x04, space_width);
        put_u32(out, 0x08, static_cast<std::uint32_t>(stride));
        put_u32(out, 0x0C, static_cast<std::uint32_t>(data_height));
        put_u32(out, 0x10, static_cast<std::uint32_t>(font_height));
        put_u32(out, 0x14, static_cast<std::uint32_t>(entries.size()));
        put_u32(out, 0x18, static_cast<std::uint32_t>(entry));
        std::copy(index.begin(), index.end(), out.begin() + 0x1C);
        std::size_t at = 0x1C + index.size();
        for (const auto& e : entries) {
            std::copy(e.begin(), e.end(), out.begin() + static_cast<std::ptrdiff_t>(at));
            at += entry;
        }
        return out;
    }

    /// FontFileD2K.SaveFont: 256 symbols by code; the space (0x20) is stored as a width
    inline std::vector<std::uint8_t> write_d2k(std::vector<symbol> symbols, int font_height, int gap) {
        REQUIRE(symbols.size() == 256);
        const auto space_width = static_cast<std::uint8_t>(symbols[0x20].width);
        symbols[0x20] = symbol{};
        const std::uint8_t first = 0x21;
        std::vector<symbol> ordered(symbols.begin() + first, symbols.end());
        ordered.insert(ordered.end(), symbols.begin(), symbols.begin() + first);
        std::size_t length = 0x408;
        for (const auto& s : ordered) {
            length += 8 + s.pixels.size();
        }
        std::vector<std::uint8_t> out(length, 0);
        out[0] = 0x01;
        out[1] = space_width;
        out[2] = first;
        out[3] = static_cast<std::uint8_t>(gap);
        out[4] = static_cast<std::uint8_t>(font_height);
        std::size_t at = 0x408;
        for (const auto& s : ordered) {
            put_u32(out, at, static_cast<std::uint32_t>(s.width));
            put_u32(out, at + 4, static_cast<std::uint32_t>(s.height));
            at += 8;
            std::copy(s.pixels.begin(), s.pixels.end(), out.begin() + static_cast<std::ptrdiff_t>(at));
            at += s.pixels.size();
        }
        return out;
    }

    /// The value a symbol shows at a pixel of its cell (its y_offset rows down), transparent outside it
    inline std::uint8_t cell_value(const symbol& s, int x, int y, std::uint8_t transparent) {
        if (x < 0 || x >= s.width || y < s.y_offset || y >= s.y_offset + s.height) {
            return transparent;
        }
        return s.at(x, y - s.y_offset);
    }

    /// Checks a loaded glyph against a symbol: its width, and every pixel of the cell's rows
    inline void check_glyph(const bitmap_font& font, char32_t code, const symbol& expected, int rows) {
        CAPTURE(static_cast<std::uint32_t>(code));
        REQUIRE(font.has_glyph(code));
        const auto glyph = font.get_glyph(code);
        CHECK(glyph.width() == expected.width);
        CHECK(font.get_spacing(code).b_space == expected.width);
        const auto transparent = font.get_transparent();
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < expected.width; ++x) {
                const auto want = cell_value(expected, x, y, transparent);
                const auto got = y < glyph.height()
                                     ? glyph.value(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y))
                                     : transparent;
                if (got != want) {
                    CAPTURE(x);
                    CAPTURE(y);
                    CHECK(static_cast<unsigned>(got) == static_cast<unsigned>(want));
                    return;
                }
            }
        }
    }
}
