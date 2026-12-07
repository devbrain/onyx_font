//
// Created by igor on 06/12/2026.
//
// Writers for the Dynamix font formats: C++ ports of the SaveFont routines of Nyerguds' Westwood
// Font Editor 1.15 (WTFPL), with the packings they read: Dynamix RLE as the editor writes it, and
// Dynamix LZW, which the editor does not write, by running the decoder's state machine forward.
//

#pragma once

#include "game_font_writers.hh"

#include <map>

namespace onyx_font::test::game {

    /// FontFileDynV1.SaveFont: 96 symbols of 8 x height, values 0 and 1, stored at 2 or 4 bits
    inline std::vector<std::uint8_t> write_dyn_v1(const std::vector<symbol>& symbols, int height, int bits) {
        REQUIRE(symbols.size() == 0x60);
        const auto all_set = static_cast<std::uint8_t>((1u << bits) - 1u);
        std::vector<std::uint8_t> out;
        for (const auto& s : symbols) {
            auto values = s.pixels;
            for (auto& v : values) {
                v = v != 0 ? all_set : std::uint8_t{0};
            }
            const auto packed = from_8bit(values, 8, height, bits, true);
            out.insert(out.end(), packed.begin(), packed.end());
        }
        return out;
    }

    /// FontFileDynV2/V3.SaveFont: symbols of one size from code `first`; v3 in a "FNT:" chunk
    inline std::vector<std::uint8_t> write_dyn_v2(const std::vector<symbol>& symbols, int width, int height, int first,
                                                  bool v3) {
        std::vector<std::uint8_t> body{static_cast<std::uint8_t>(width), static_cast<std::uint8_t>(height),
                                       static_cast<std::uint8_t>(first), static_cast<std::uint8_t>(symbols.size())};
        for (const auto& s : symbols) {
            const auto packed = from_8bit(s.pixels, width, height, 1, true);
            body.insert(body.end(), packed.begin(), packed.end());
        }
        if (!v3) {
            return body;
        }
        std::vector<std::uint8_t> out(8, 0);
        put_tag(out, 0, "FNT:");
        put_u32(out, 4, static_cast<std::uint32_t>(body.size()));
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }

    /// Dynamix RLE as RleCompressionHighBitRepeat writes it: runs of 3 or more repeat, the rest copies
    inline std::vector<std::uint8_t> dynamix_rle_encode(const std::vector<std::uint8_t>& in) {
        std::vector<std::uint8_t> out;
        std::size_t i = 0;
        std::vector<std::uint8_t> copy;
        const auto flush = [&] {
            if (!copy.empty()) {
                out.push_back(static_cast<std::uint8_t>(copy.size()));
                out.insert(out.end(), copy.begin(), copy.end());
                copy.clear();
            }
        };
        while (i < in.size()) {
            std::size_t run = 1;
            while (i + run < in.size() && in[i + run] == in[i] && run < 0x7F) {
                ++run;
            }
            if (run >= 3) {
                flush();
                out.push_back(static_cast<std::uint8_t>(0x80 | run));
                out.push_back(in[i]);
                i += run;
            } else {
                copy.push_back(in[i++]);
                if (copy.size() == 0x7F) {
                    flush();
                }
            }
        }
        flush();
        return out;
    }

    /// Dynamix LZW: greedy LZW, codes sized as the decoder will size them; a reset (0x100) and the
    /// padding the decoder skips after every `reset_after` codes (0: none)
    inline std::vector<std::uint8_t> dynamix_lzw_encode(const std::vector<std::uint8_t>& in,
                                                        std::size_t reset_after = 0) {
        std::vector<std::uint8_t> out;
        std::size_t bit = 0;
        const auto put = [&](unsigned value, unsigned count) {
            for (unsigned i = 0; i < count; ++i, ++bit) {
                if ((bit >> 3) >= out.size()) {
                    out.push_back(0);
                }
                out[bit >> 3] |= static_cast<std::uint8_t>(((value >> i) & 1u) << (bit & 7u));
            }
        };
        // Zero bits: the padding after a reset, up to 96 of them
        const auto pad = [&](unsigned count) {
            bit += count;
            out.resize((bit + 7) / 8, 0);
        };

        std::map<std::vector<std::uint8_t>, unsigned> dict;
        unsigned next = 0; // the encoder's next entry
        // The decoder's state, run alongside
        unsigned dict_size = 0, dict_max = 0, code_size = 0, cache_bits = 0;
        bool full = false, have_prev = false;
        const auto reset = [&] {
            dict.clear();
            for (unsigned i = 0; i < 0x100; ++i) {
                dict[{static_cast<std::uint8_t>(i)}] = i;
            }
            next = 0x101;
            dict_size = 0x101;
            dict_max = 0x200;
            code_size = 9;
            cache_bits = 0;
            full = false;
            have_prev = false;
        };
        const auto emit = [&](unsigned code) {
            put(code, code_size);
            cache_bits += code_size;
            if (cache_bits >= code_size * 8) {
                cache_bits -= code_size * 8;
            }
            if (code == 0x100) {
                if (cache_bits > 0) {
                    pad(code_size * 8 - cache_bits);
                }
                reset();
                return;
            }
            if (have_prev && !full) {
                if (dict_size == dict_max && code_size == 12) {
                    full = true;
                } else {
                    ++dict_size;
                    cache_bits = 0;
                    if (dict_size == dict_max && code_size < 12) {
                        dict_max *= 2;
                        ++code_size;
                    }
                }
            }
            have_prev = true;
        };

        reset();
        std::vector<std::uint8_t> w;
        std::size_t codes = 0;
        for (const auto c : in) {
            auto wc = w;
            wc.push_back(c);
            if (w.empty() || dict.contains(wc)) {
                w = std::move(wc);
                continue;
            }
            emit(dict.at(w));
            if (next < 0x1000) {
                dict[wc] = next++;
            }
            w = {c};
            if (reset_after != 0 && ++codes == reset_after) {
                emit(0x100);
                codes = 0;
            }
        }
        if (!w.empty()) {
            emit(dict.at(w));
        }
        return out;
    }

    enum class dyn_packing { none = 0, rle = 1, lzw = 2 };

    /// FontFileDynV4.SaveFont(asV5): symbols of the font's height from code `first`
    inline std::vector<std::uint8_t> write_dyn_v4v5(const std::vector<symbol>& symbols, int first, int font_width,
                                                    int font_height, int baseline, dyn_packing packing, bool v5,
                                                    bool optimise, std::size_t lzw_reset_after = 0) {
        std::vector<std::vector<std::uint8_t>> images;
        for (const auto& s : symbols) {
            REQUIRE((s.width == 0 || s.height == font_height));
            images.push_back(v5 ? s.pixels : from_8bit(s.pixels, s.width, s.height, 1, true));
        }
        std::size_t data_size = 0;
        const auto offsets = image_index(images, data_size, true, optimise);
        const std::size_t n = symbols.size();
        std::vector<std::uint8_t> data(n * 3, 0);
        for (std::size_t i = 0; i < n; ++i) {
            put_u16(data, i * 2, static_cast<unsigned>(offsets[i]));
            data[n * 2 + i] = static_cast<std::uint8_t>(symbols[i].width);
        }
        for (const auto& image : images) {
            data.insert(data.end(), image.begin(), image.end());
        }
        REQUIRE(data.size() <= 0xFFFF);
        std::vector<std::uint8_t> packed = data;
        if (packing == dyn_packing::rle) {
            packed = dynamix_rle_encode(data);
        } else if (packing == dyn_packing::lzw) {
            packed = dynamix_lzw_encode(data, lzw_reset_after);
        }
        std::vector<std::uint8_t> out(0x15, 0);
        put_tag(out, 0, "FNT:");
        put_u32(out, 4, static_cast<std::uint32_t>(0x15 - 8 + packed.size()));
        out[0x08] = v5 ? 0xFD : 0xFF;
        out[0x09] = static_cast<std::uint8_t>(font_width);
        out[0x0A] = static_cast<std::uint8_t>(font_height);
        out[0x0B] = static_cast<std::uint8_t>(baseline);
        out[0x0C] = static_cast<std::uint8_t>(first);
        out[0x0D] = static_cast<std::uint8_t>(n);
        put_u16(out, 0x0E, static_cast<unsigned>(data.size()));
        out[0x10] = static_cast<std::uint8_t>(packing);
        put_u32(out, 0x11, static_cast<std::uint32_t>(data.size()));
        out.insert(out.end(), packed.begin(), packed.end());
        return out;
    }

    /// FontFileDynV6.SaveFont, but byte 0x0C the flags Front Page Sports Football Pro reads there
    /// (the editor wrote its width less its baseline): bit 0, symbols of their own widths, each
    /// found through the offsets and widths; without it, every symbol the font's width, one after
    /// another, and no tables. Bit 1, a byte a pixel; without it, 1 bit in rows of whole bytes.
    inline std::vector<std::uint8_t> write_dyn_v6(const std::vector<symbol>& symbols, int first, int font_width,
                                                  int font_height, unsigned flags, int underline, bool optimise) {
        const bool own_widths = (flags & 0x01u) != 0;
        const bool byte_pixels = (flags & 0x02u) != 0;
        std::vector<std::vector<std::uint8_t>> images;
        for (const auto& s : symbols) {
            REQUIRE((own_widths || s.width == font_width));
            images.push_back(byte_pixels ? s.pixels : from_8bit(s.pixels, s.width, s.height, 1, true));
        }
        const std::size_t n = symbols.size();
        std::vector<std::size_t> offsets;
        if (own_widths) {
            std::size_t data_size = 0;
            offsets = image_index(images, data_size, true, optimise);
        }
        const std::size_t offsets_at = own_widths ? 0x12 : 0;
        const std::size_t widths_at = own_widths ? offsets_at + n * 2 : 0;
        const std::size_t data_at = own_widths ? widths_at + n : 0x12;
        std::vector<std::uint8_t> out(8 + data_at, 0);
        put_tag(out, 0, "FNT:");
        put_u32(out, 0x08, static_cast<std::uint32_t>(offsets_at));
        put_u32(out, 0x0C, static_cast<std::uint32_t>(widths_at));
        put_u32(out, 0x10, static_cast<std::uint32_t>(data_at));
        out[0x14] = static_cast<std::uint8_t>(flags);
        out[0x15] = static_cast<std::uint8_t>(underline);
        out[0x16] = static_cast<std::uint8_t>(first);
        out[0x17] = static_cast<std::uint8_t>(n);
        out[0x18] = static_cast<std::uint8_t>(font_width);
        out[0x19] = static_cast<std::uint8_t>(font_height);
        for (std::size_t i = 0; own_widths && i < n; ++i) {
            put_u16(out, 8 + offsets_at + i * 2, static_cast<unsigned>(offsets[i]));
            out[8 + widths_at + i] = static_cast<std::uint8_t>(symbols[i].width);
        }
        for (const auto& image : images) {
            out.insert(out.end(), image.begin(), image.end());
        }
        put_u32(out, 4, static_cast<std::uint32_t>(out.size() - 8));
        return out;
    }

    /// FontFileDynSQ5.SaveFont: symbols by code from 0, each with its size; `pad` header bytes first
    inline std::vector<std::uint8_t> write_dyn_sq5(const std::vector<symbol>& symbols, int line_height, bool optimise,
                                                   std::uint8_t pad = 0x20) {
        std::vector<std::vector<std::uint8_t>> images;
        for (const auto& s : symbols) {
            auto image = from_8bit(s.pixels, s.width, s.height, 1, true);
            image.insert(image.begin(), {static_cast<std::uint8_t>(s.width), static_cast<std::uint8_t>(s.height)});
            images.push_back(std::move(image));
        }
        const std::size_t n = symbols.size();
        std::size_t data_offset = 6 + n * 2;
        const auto offsets = image_index(images, data_offset, false, optimise);
        std::vector<std::uint8_t> out(2 + pad, 0x5A); // the padding is never read
        out[0] = 0x87;
        out[1] = pad;
        std::vector<std::uint8_t> header(6 + n * 2, 0);
        put_u16(header, 2, static_cast<unsigned>(n));
        put_u16(header, 4, static_cast<unsigned>(line_height));
        for (std::size_t i = 0; i < n; ++i) {
            put_u16(header, 6 + i * 2, static_cast<unsigned>(offsets[i]));
        }
        out.insert(out.end(), header.begin(), header.end());
        for (const auto& image : images) {
            out.insert(out.end(), image.begin(), image.end());
        }
        return out;
    }
}
