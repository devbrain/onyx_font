//
// Created by igor on 06/12/2026.
//
// Writers for the single-game font formats of Nyerguds' Westwood Font Editor 1.15 (WTFPL): ports
// of its SaveFont routines where it has them (KORT, ESI, Cent, KotB, Tran, Jazz, JazzC, Emo,
// Mythos), and the layout its loader reads where it has none (DotWriter); packings as the
// loaders read them.
//

#pragma once

#include "game_font_writers_dynamix.hh"

namespace onyx_font::test::game {

    /// The symbol with the rows from @p rows down cleared
    inline symbol confine(symbol s, int rows, std::uint8_t transparent = 0) {
        for (int y = rows; y < s.height; ++y) {
            for (int x = 0; x < s.width; ++x) {
                s.pixels[static_cast<std::size_t>(y * s.width + x)] = transparent;
            }
        }
        return s;
    }

    /// The symbol cut or padded on the right and at the bottom
    inline symbol resized(const symbol& s, int width, int height, std::uint8_t fill = 0) {
        symbol r{width, height, s.y_offset, std::vector<std::uint8_t>(static_cast<std::size_t>(width * height), fill)};
        for (int y = 0; y < std::min(height, s.height); ++y) {
            for (int x = 0; x < std::min(width, s.width); ++x) {
                r.pixels[static_cast<std::size_t>(y * width + x)] = s.at(x, y);
            }
        }
        return r;
    }

    /// FontFileKort.SaveFont: 96 symbols of the font's height; each rises height - y_offset rows
    inline std::vector<std::uint8_t> write_kort(const std::vector<symbol>& symbols, int row_bytes, int height) {
        REQUIRE(symbols.size() == 0x60);
        const auto glyph_bytes = static_cast<std::size_t>(row_bytes * height);
        std::vector<std::uint8_t> out(2 + 0xC0, 0);
        out[0] = static_cast<std::uint8_t>(row_bytes);
        out[1] = static_cast<std::uint8_t>(height);
        for (std::size_t i = 0; i < 0x60; ++i) {
            const auto& s = symbols[i];
            REQUIRE(s.height == height);
            out[2 + i] = static_cast<std::uint8_t>(s.width);
            out[2 + 0x60 + i] = static_cast<std::uint8_t>(std::clamp(height - s.y_offset, 0, height));
            auto bits = from_8bit(s.pixels, s.width, height, 1, true);
            bits.resize(glyph_bytes, 0);
            out.insert(out.end(), bits.begin(), bits.end());
        }
        return out;
    }

    constexpr std::uint8_t esi_key[] = {0xA8, 0xC3, 0xA9, 0xB1, 0xB9, 0xB8, 0xB4,
                                        0xD7, 0xCB, 0xCD, 0xC1, 0xD3, 0xCF, 0xCE};

    /// FontFileEsi.SaveFont, with a slot shift (the editor writes 1): symbols for codes from 0x21,
    /// each `height` rows; rows rounded up to 8; the space's width in slot 0x5E
    inline std::vector<std::uint8_t> write_esi(const std::vector<symbol>& symbols, int height, int row_bytes,
                                               int shift, int byte_0a, int space_width) {
        const std::size_t n = symbols.size();
        const int rows = (height + 7) / 8 * 8;
        const auto glyph_bytes = static_cast<std::size_t>(row_bytes * rows);
        std::vector<std::uint8_t> out(0x6D + glyph_bytes * n, 0);
        out[0x01] = static_cast<std::uint8_t>(n);
        out[0x02] = static_cast<std::uint8_t>(shift);
        out[0x05] = static_cast<std::uint8_t>(height);
        put_u16(out, 6, static_cast<unsigned>(row_bytes));
        put_u16(out, 8, static_cast<unsigned>(glyph_bytes));
        out[0x0A] = static_cast<std::uint8_t>(byte_0a);
        out[0x0D + 0x5E] = static_cast<std::uint8_t>(space_width);
        std::vector<std::uint8_t> data(glyph_bytes * n, 0);
        for (std::size_t i = 0; i < n; ++i) {
            const auto slot = static_cast<std::size_t>(shift - 1) + i;
            out[0x0D + slot % 0x5F] = static_cast<std::uint8_t>(symbols[i].width);
            const auto full = resized(symbols[i], row_bytes * 8, height);
            const auto bits = from_8bit(full.pixels, full.width, height, 1, true);
            std::copy(bits.begin(), bits.end(), data.begin() + static_cast<std::ptrdiff_t>((slot % n) * glyph_bytes));
        }
        for (std::size_t i = 0; i < data.size(); ++i) {
            out[0x6D + i] = static_cast<std::uint8_t>(data[i] ^ esi_key[i % sizeof(esi_key)]);
        }
        return out;
    }

    /// DotWriter, as its loader reads it: symbols for codes from 0x21, each `width` x 8 (or 7) x
    /// `blocks`, cut to their own widths; the space's width first
    inline std::vector<std::uint8_t> write_dot_writer(const std::vector<symbol>& symbols, int width, int blocks,
                                                      bool seven_bit, int header_height, int version,
                                                      int space_width) {
        const int block_height = seven_bit ? 7 : 8;
        const std::size_t glyph_bytes = static_cast<std::size_t>(width * blocks);
        const std::size_t n = symbols.size() + 1;
        std::vector<std::uint8_t> out(glyph_bytes * n + n, 0);
        put_u16(out, 0, static_cast<unsigned>(glyph_bytes));
        out[2] = static_cast<std::uint8_t>(width);
        out[4] = static_cast<std::uint8_t>(header_height);
        out[5] = static_cast<std::uint8_t>(version);
        out[6] = static_cast<std::uint8_t>(blocks);
        out[8] = static_cast<std::uint8_t>(n);
        out[glyph_bytes * n] = static_cast<std::uint8_t>(space_width);
        for (std::size_t s = 1; s < n; ++s) {
            const auto full = resized(symbols[s - 1], width, block_height * blocks);
            for (int block = 0; block < blocks; ++block) {
                for (int x = 0; x < width; ++x) {
                    std::uint8_t column = seven_bit ? 0x80 : 0;
                    for (int y = 0; y < block_height; ++y) {
                        if (full.at(x, block * block_height + y) != 0) {
                            column |= static_cast<std::uint8_t>(1u << (seven_bit ? y : 7 - y));
                        }
                    }
                    out[s * glyph_bytes + static_cast<std::size_t>(block * width + x)] = column;
                }
            }
            out[glyph_bytes * n + s] = static_cast<std::uint8_t>(symbols[s - 1].width);
        }
        return out;
    }

    /// FontFileCent.SaveFont: 96 symbols up to 8 wide, the font's height, each with its y offset
    inline std::vector<std::uint8_t> write_cent(const std::vector<symbol>& symbols, int height) {
        REQUIRE(symbols.size() == 0x60);
        std::vector<std::uint8_t> out(0xC0, 0);
        for (std::size_t i = 0; i < 0x60; ++i) {
            out[i] = static_cast<std::uint8_t>(symbols[i].width);
            out[0x60 + i] = static_cast<std::uint8_t>(symbols[i].y_offset);
            auto bits = from_8bit(symbols[i].pixels, symbols[i].width, height, 1, true);
            bits.resize(static_cast<std::size_t>(height), 0);
            out.insert(out.end(), bits.begin(), bits.end());
        }
        return out;
    }

    /// FontFileKotB.SaveFont: 91 symbols up to 8 wide, 6 rows
    inline std::vector<std::uint8_t> write_kotb(const std::vector<symbol>& symbols) {
        REQUIRE(symbols.size() == 0x5B);
        std::vector<std::uint8_t> out;
        for (const auto& s : symbols) {
            out.push_back(static_cast<std::uint8_t>(s.width));
        }
        for (const auto& s : symbols) {
            auto bits = from_8bit(s.pixels, s.width, 6, 1, true);
            bits.resize(6, 0);
            out.insert(out.end(), bits.begin(), bits.end());
        }
        return out;
    }

    /// FontFileTran.SaveFont, for the 96 symbols of codes 0x20-0x7F: 8x8, the leftmost pixel in the
    /// lowest bit, the rest of the 1,024 bytes `padding`
    inline std::vector<std::uint8_t> write_tran(const std::vector<symbol>& symbols, std::uint8_t padding = 0) {
        REQUIRE(symbols.size() == 96);
        std::vector<std::uint8_t> out(0x400, padding);
        put_u32(out, 0, 0x03001100);
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            const auto bits = from_8bit(symbols[i].pixels, 8, 8, 1, false);
            std::copy(bits.begin(), bits.end(), out.begin() + static_cast<std::ptrdiff_t>(4 + i * 8));
        }
        return out;
    }

    /// FontFileJazz.SaveFont: symbols in table order, widths a multiple of 4, in Mode X planes
    inline std::vector<std::uint8_t> write_jazz(const std::vector<symbol>& symbols) {
        std::vector<std::uint8_t> out(2, 0);
        put_u16(out, 0, static_cast<unsigned>(symbols.size()));
        for (const auto& s : symbols) {
            REQUIRE(s.width % 4 == 0);
            const std::size_t plane = static_cast<std::size_t>(s.width / 4 * s.height);
            std::vector<std::uint8_t> head(8, 0);
            put_u16(head, 0, static_cast<unsigned>(s.width / 4));
            put_u16(head, 2, static_cast<unsigned>(s.height));
            put_u16(head, 4, static_cast<unsigned>(plane));
            out.insert(out.end(), head.begin(), head.end());
            for (std::size_t j = 0; j < 4; ++j) {
                for (std::size_t k = 0; k < plane; ++k) {
                    out.push_back(s.pixels[k * 4 + j]);
                }
            }
        }
        return out;
    }

    /// JazzRleCompression.RleEncodeJazz: Dynamix RLE of all but the last byte, then a copy of 0 and
    /// the last byte; a u16 length first
    inline std::vector<std::uint8_t> jazz_rle_encode(const std::vector<std::uint8_t>& in) {
        REQUIRE(!in.empty());
        auto packed = dynamix_rle_encode(std::vector<std::uint8_t>(in.begin(), in.end() - 1));
        packed.push_back(0x00);
        packed.push_back(in.back());
        std::vector<std::uint8_t> out(2, 0);
        put_u16(out, 0, static_cast<unsigned>(packed.size()));
        out.insert(out.end(), packed.begin(), packed.end());
        return out;
    }

    /// FontFileJazzC.SaveFont: an entry per table index (none: no glyph), packed
    inline std::vector<std::uint8_t> write_jazz_c(const std::vector<std::optional<symbol>>& entries, int space_width,
                                                  int line_height) {
        std::vector<std::uint8_t> out;
        for (const char c : std::string_view{"Digital Dimensions"}) {
            out.push_back(static_cast<std::uint8_t>(c));
        }
        out.push_back(0x1A);
        out.push_back(static_cast<std::uint8_t>(space_width));
        out.push_back(static_cast<std::uint8_t>(line_height));
        out.push_back(0);
        out.push_back(0);
        for (const auto& e : entries) {
            if (!e) {
                out.push_back(0);
                out.push_back(0);
                continue;
            }
            std::vector<std::uint8_t> raw(4, 0);
            put_u16(raw, 0, static_cast<unsigned>(e->width));
            put_u16(raw, 2, static_cast<unsigned>(e->height));
            raw.insert(raw.end(), e->pixels.begin(), e->pixels.end());
            std::vector<std::uint8_t> size(2, 0);
            put_u16(size, 0, static_cast<unsigned>(raw.size()));
            out.insert(out.end(), size.begin(), size.end());
            const auto packed = jazz_rle_encode(raw);
            out.insert(out.end(), packed.begin(), packed.end());
        }
        return out;
    }

    /// PppCompression.CompressPppRle: runs of 4 or more, and every 0xFF, as 0xFF, the byte, a u16 count
    inline std::vector<std::uint8_t> ppp_rle_encode(const std::vector<std::uint8_t>& in) {
        std::vector<std::uint8_t> out;
        for (std::size_t i = 0; i < in.size();) {
            std::size_t run = 1;
            while (i + run < in.size() && in[i + run] == in[i] && run < 0xFFFF) {
                ++run;
            }
            if (run >= 4 || in[i] == 0xFF) {
                out.push_back(0xFF);
                out.push_back(in[i]);
                out.push_back(static_cast<std::uint8_t>(run & 0xFF));
                out.push_back(static_cast<std::uint8_t>(run >> 8));
                i += run;
            } else {
                out.push_back(in[i++]);
            }
        }
        return out;
    }

    /// FontFileEmo.SaveFont: a symbol (17 high, up to 17 wide) or none for codes 0-254; equal
    /// pictures stored once; the space's width at the end of the widths
    inline std::vector<std::uint8_t> write_emo(const std::vector<std::optional<symbol>>& by_code, int space_width) {
        REQUIRE(by_code.size() == 0xFF);
        std::vector<std::uint8_t> data(0x200, 0);
        std::vector<std::vector<std::uint8_t>> images;
        for (std::size_t c = 0; c < 0xFF; ++c) {
            if (!by_code[c] || by_code[c]->width == 0) {
                continue;
            }
            const auto image = resized(*by_code[c], 17, 17).pixels;
            auto it = std::find(images.begin(), images.end(), image);
            if (it == images.end()) {
                images.push_back(image);
                it = images.end() - 1;
            }
            data[c] = static_cast<std::uint8_t>(it - images.begin());
            data[0x100 + c] = static_cast<std::uint8_t>(by_code[c]->width);
        }
        data[0x1FF] = static_cast<std::uint8_t>(space_width);
        for (const auto& image : images) {
            data.insert(data.end(), image.begin(), image.end());
        }
        return ppp_rle_encode(data);
    }

    /// Mythos flag RLE: the flag, a byte and a count repeat the byte; runs of 3 or more, and every
    /// flag byte, so
    inline std::vector<std::uint8_t> mythos_flag_rle_encode(const std::vector<std::uint8_t>& in, std::uint8_t flag) {
        std::vector<std::uint8_t> out{flag};
        for (std::size_t i = 0; i < in.size();) {
            std::size_t run = 1;
            while (i + run < in.size() && in[i + run] == in[i] && run < 0xFF) {
                ++run;
            }
            if (run >= 3 || in[i] == flag) {
                out.insert(out.end(), {flag, in[i], static_cast<std::uint8_t>(run)});
                i += run;
            } else {
                out.push_back(in[i++]);
            }
        }
        return out;
    }

    /// Mythos collapsed transparency: per row, a count of transparent pixels, then a count of
    /// pixels to copy, until the row ends (an unused byte first)
    inline std::vector<std::uint8_t> mythos_collapsed_encode(const symbol& s, std::uint8_t transparent) {
        std::vector<std::uint8_t> out{0};
        for (int y = 0; y < s.height; ++y) {
            int x = 0;
            while (x < s.width) {
                int fill = 0;
                while (x + fill < s.width && fill < 0xFF && s.at(x + fill, y) == transparent) {
                    ++fill;
                }
                out.push_back(static_cast<std::uint8_t>(fill));
                x += fill;
                if (x == s.width) {
                    break;
                }
                int copy = 0;
                while (x + copy < s.width && copy < 0xFF && s.at(x + copy, y) != transparent) {
                    ++copy;
                }
                out.push_back(static_cast<std::uint8_t>(copy));
                for (int i = 0; i < copy; ++i) {
                    out.push_back(s.at(x + i, y));
                }
                x += copy;
            }
        }
        return out;
    }

    enum class mythos_packing { none, flag_rle, collapsed };

    /// FontFileMythos.SaveFont (which writes no packing), with the packings its loader reads:
    /// symbols for codes from 0x21
    inline std::vector<std::uint8_t> write_mythos(const std::vector<symbol>& symbols,
                                                  const std::vector<mythos_packing>& packings) {
        std::vector<std::uint8_t> out;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            const auto& s = symbols[i];
            const auto packing = packings[i % packings.size()];
            std::vector<std::uint8_t> head(8, 0);
            put_u16(head, 0, static_cast<unsigned>(s.width - 1) & 0xFFFFu);
            put_u16(head, 2, static_cast<unsigned>(s.height - 1) & 0xFFFFu);
            head[5] = packing == mythos_packing::none ? 0 : 1;
            head[7] = static_cast<std::uint8_t>(s.y_offset);
            out.insert(out.end(), head.begin(), head.end());
            if (packing == mythos_packing::none) {
                out.insert(out.end(), s.pixels.begin(), s.pixels.end());
                continue;
            }
            const auto body = packing == mythos_packing::flag_rle ? mythos_flag_rle_encode(s.pixels, 0xF0)
                                                                  : mythos_collapsed_encode(s, 0xFF);
            std::vector<std::uint8_t> size(2, 0);
            put_u16(size, 0, static_cast<unsigned>(body.size() + 2 + 8));
            out.insert(out.end(), size.begin(), size.end());
            out.insert(out.end(), body.begin(), body.end());
        }
        return out;
    }
}
