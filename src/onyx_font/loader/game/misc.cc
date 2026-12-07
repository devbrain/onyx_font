//
// Created by igor on 06/12/2026.
//
// Fonts of single games and tools (ported from Nyerguds' Westwood Font Editor 1.15, WTFPL:
// FontFileKort, FontFileEsi, FontFileDotWriter, FontFileCent, FontFileEmo, FontFileMythos,
// FontFileKotB, FontFileTran).
//

#include "loader/game/decompress.hh"
#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <algorithm>
#include <array>
#include <iterator>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // =====================================================================
        // KORTFont: King Arthur's Knights of the Round Table; 96 glyphs from code 0x20, 1 bit
        //
        //   u8 row bytes | u8 height | u8 widths[96] | u8 rises[96] | per glyph: height x row bytes
        //
        // A glyph's rows are packed at its own width's stride in its block; its top is `rise` rows
        // above the cell's bottom.
        // =====================================================================
        constexpr std::string_view kort_name = "KORTFont";
        constexpr std::size_t kort_glyphs = 0x60;
        constexpr std::size_t kort_data = 2 + kort_glyphs * 2;

        struct kort_layout {
            int height = 0;
            std::size_t glyph_bytes = 0;
        };

        kort_layout read_kort(const reader& in) {
            in.require(in.size() >= kort_data, "the file is too short for the header");
            in.require((in.size() - 2) % kort_glyphs == 0, "the file's", in.size(), "bytes are not 2 and",
                       kort_glyphs, "glyphs");
            const std::size_t row_bytes = in.u8(0);
            kort_layout layout;
            layout.height = in.u8(1);
            layout.glyph_bytes = row_bytes * static_cast<std::size_t>(layout.height);
            for (std::size_t i = 0; i < kort_glyphs; ++i) {
                in.require(in.u8(2 + i) <= row_bytes * 8, "glyph", i, "is wider than rows of", row_bytes, "bytes");
                in.require(in.u8(2 + kort_glyphs + i) <= layout.height, "glyph", i, "rises above the cell");
            }
            (void)in.bytes(kort_data, layout.glyph_bytes * kort_glyphs);
            return layout;
        }

        // =====================================================================
        // ESI Font: Empire: Wargame of the Century; 1 bit, the glyph data XORed with a key
        //
        //   u8 | u8 glyphs | i8 shift | u8 | u8 | u8 height | u16 row bytes | u16 glyph bytes
        //   | u8 | u8 | u8 | u8 widths[0x5F] | u8 | glyph data
        //
        // The glyph for code 0x21 + i is in slot shift - 1 + i: its data that many glyphs in (round
        // the data), its width widths[slot % 0x5F]. The space is slot 0x5E's width, if set.
        // Byte 0x0A is no baseline, though the editor read it as one: Empire's GOTHIC1.ESI stores 10
        // there, inside its letters, which end on row 16 (and 3, 19 - 16, in byte 0x0B). The
        // baseline comes from the ink.
        // =====================================================================
        constexpr std::string_view esi_name = "ESI Font";
        constexpr std::size_t esi_data = 0x6D;
        constexpr std::size_t esi_widths = 0x0D;
        constexpr std::size_t esi_slots = 0x5F;
        constexpr std::array<std::uint8_t, 14> esi_key{0xA8, 0xC3, 0xA9, 0xB1, 0xB9, 0xB8, 0xB4,
                                                       0xD7, 0xCB, 0xCD, 0xC1, 0xD3, 0xCF, 0xCE};

        struct esi_layout {
            std::size_t count = 0;
            int shift = 0;
            int height = 0;
            std::size_t row_bytes = 0;
            std::size_t glyph_bytes = 0;
        };

        esi_layout read_esi(const reader& in) {
            in.require(in.size() >= esi_data, "the file is too short for the header");
            esi_layout layout;
            layout.count = in.u8(1);
            layout.shift = static_cast<std::int8_t>(in.u8(2));
            layout.height = in.u8(5);
            layout.row_bytes = in.u16(6);
            layout.glyph_bytes = in.u16(8);
            in.require(layout.count > 0, "the font has no glyphs");
            in.require(0x20 + layout.count <= 0xFF, "the glyphs run past code 255");
            in.require(layout.height > 0 && layout.row_bytes > 0 && layout.glyph_bytes > 0, "the glyphs are",
                       layout.row_bytes, "row bytes,", layout.height, "rows,", layout.glyph_bytes, "bytes");
            in.require(layout.shift >= 1, "the slot shift", layout.shift, "puts glyphs before the first slot");
            in.require(in.size() - esi_data == layout.glyph_bytes * layout.count, "the glyph data is",
                       in.size() - esi_data, "bytes, not", layout.count, "glyphs of", layout.glyph_bytes);
            return layout;
        }

        // =====================================================================
        // DotWriter font: printer fonts; glyphs of columns of 8 (or 7) pixels in stacked blocks
        //
        //   u16 glyph bytes | u8 width | u8 | u8 header height | u8 version | u8 blocks | u8 | u8 glyphs
        //
        // The header is glyph 0; glyph s (code 0x20 + s) is s glyph bytes in, `blocks` blocks of
        // `width` bytes, a column of pixels each: 8, the top in the highest bit, or 7, the top in the
        // lowest, when every glyph byte has its high bit set. Then u8 widths[glyphs], [0] the space's.
        // =====================================================================
        constexpr std::string_view dot_writer_name = "DotWriter font";

        struct dot_writer_layout {
            std::size_t glyph_bytes = 0;
            int width = 0;
            int blocks = 0;
            std::size_t count = 0;
            std::size_t widths = 0;
            bool seven_bit = false;
            int block_height = 8;
            int usable_height = 0; // the header's height, 0 if it makes no sense
        };

        dot_writer_layout read_dot_writer(const reader& in) {
            in.require(in.size() >= 0x0A, "the file is too short for the header");
            dot_writer_layout layout;
            layout.glyph_bytes = in.u16(0);
            layout.width = in.u8(2);
            const int header_height = in.u8(4);
            const int version = in.u8(5);
            layout.blocks = in.u8(6);
            layout.count = in.u8(8);
            in.require(layout.width > 0, "the glyphs have no width");
            const auto width = static_cast<std::size_t>(layout.width);
            in.require(layout.glyph_bytes % width == 0, "the glyph size is not a whole number of columns");
            in.require(layout.blocks > 0 && layout.glyph_bytes / width == static_cast<std::size_t>(layout.blocks),
                       "the glyph size is not", layout.blocks, "blocks");
            in.require(layout.count > 0 && 0x20 + layout.count - 1 <= 0xFF, "the font has", layout.count, "glyphs");
            layout.widths = layout.glyph_bytes * layout.count;
            (void)in.bytes(layout.widths, layout.count);

            const auto glyph_data = in.data().subspan(layout.glyph_bytes, layout.widths - layout.glyph_bytes);
            layout.seven_bit = std::all_of(glyph_data.begin(), glyph_data.end(),
                                           [](std::uint8_t b) { return (b & 0x80u) != 0; });
            layout.block_height = layout.seven_bit ? 7 : 8;
            const int glyph_height = layout.block_height * layout.blocks;
            int usable = header_height;
            if (version >= 3) {
                usable = glyph_height
                         - ((layout.seven_bit && (header_height & 0x80) != 0) ? (header_height ^ 0x80) : header_height);
            }
            layout.usable_height = usable > 0 && usable < glyph_height ? usable : 0;
            return layout;
        }

        // =====================================================================
        // CentFont: Centurion: Defender of Rome; 96 glyphs from code 0x20, 1 bit, up to 8 wide
        //
        //   u8 widths[96] | u8 y offsets[96] | per glyph: height rows of a byte
        //
        // The height is the file size's. Centurion sets one pixel between characters (its own font
        // descriptors say 1, for both fonts), so a character advances its width + 1.
        // =====================================================================
        constexpr std::string_view cent_name = "CentFont";
        constexpr std::size_t cent_glyphs = 0x60;
        constexpr std::size_t cent_data = cent_glyphs * 2;

        int read_cent(const reader& in) {
            in.require(in.size() >= cent_data && in.size() % cent_glyphs == 0, "the file's", in.size(),
                       "bytes are not", cent_glyphs, "glyphs");
            const int height = static_cast<int>((in.size() - cent_data) / cent_glyphs);
            in.require(height > 0, "the glyphs have no rows");
            for (std::size_t i = 0; i < cent_glyphs; ++i) {
                in.require(in.u8(i) <= 8, "glyph", i, "is wider than 8");
            }
            return height;
        }

        // =====================================================================
        // EmoFnt: Cover Girl Strip Poker; 8 bits, PPP RLE packed
        //
        //   u8 images[255] | u8 widths[255] | u8 space width | images of 17 x 17
        //
        // The glyph for code c is image images[c] cut to widths[c]; width 0: an empty glyph.
        // =====================================================================
        constexpr std::string_view emo_name = "EmoFnt (CGSP)";
        constexpr int emo_side = 17;
        constexpr std::size_t emo_image = emo_side * emo_side;
        constexpr std::size_t emo_codes = 0xFF;
        constexpr std::size_t emo_data = 0x200;

        std::vector<std::uint8_t> read_emo(const reader& in) {
            auto data = ppp_rle_decode(in, emo_image * emo_codes + emo_data);
            in.require(data.size() >= emo_data, "the data is too short for the tables");
            in.require((data.size() - emo_data) % emo_image == 0, "the data is not whole images");
            const std::size_t images = (data.size() - emo_data) / emo_image;
            for (std::size_t c = 0; c < emo_codes; ++c) {
                const int width = data[0x100 + c];
                in.require(width <= emo_side, "glyph", c, "is", width, "wide, more than", emo_side);
                in.require(width == 0 || data[c] < images, "glyph", c, "shows image", static_cast<unsigned>(data[c]),
                           "of", images);
            }
            return data;
        }

        // =====================================================================
        // MythFont: Mythos Software (The Lost Files of Sherlock Holmes, Bodyworks Voyager); 8 bits,
        // 0xFF transparent, glyphs from code 0x21
        //
        //   per glyph: i16 width - 1 | i16 height - 1 | u8 | u8 packing (0 none, 1 packed) | u8 x
        //   | u8 y offset | data
        //
        // Packed data: u16 size (the 8 header bytes counted), then flag RLE or collapsed transparency.
        // The space is 4 pixels wide. Sherlock Holmes sets one pixel between characters, so a
        // character advances its width + 1 and a space 5.
        // =====================================================================
        constexpr std::string_view mythos_name = "MythFont";
        constexpr std::uint8_t mythos_transparent = 0xFF;

        std::vector<game_glyph> read_mythos(const reader& in) {
            in.require(in.size() >= 8, "the file is too short for a glyph");
            std::vector<game_glyph> glyphs;
            for (std::size_t at = 0; at < in.size();) {
                in.require(0x21 + glyphs.size() <= 0xFF, "the glyphs run past code 255");
                game_glyph g;
                g.width = static_cast<std::int16_t>(in.u16(at)) + 1;
                g.height = static_cast<std::int16_t>(in.u16(at + 2)) + 1;
                in.require(g.width >= 0 && g.height >= 0, "glyph", glyphs.size(), "is", g.width, "x", g.height);
                const unsigned packing = in.u8(at + 5);
                g.y_offset = in.u8(at + 7);
                at += 8;
                const std::size_t size = static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height);
                if (packing == 0) {
                    const auto bytes = in.bytes(at, size);
                    g.pixels.assign(bytes.begin(), bytes.end());
                    at += size;
                } else {
                    in.require(packing == 1, "glyph", glyphs.size(), "has the unknown packing", packing);
                    const std::size_t block = in.u16(at);
                    in.require(block >= 8, "glyph", glyphs.size(), "has the packed size", block);
                    const reader packed(in.bytes(at, block - 8), in.format());
                    auto pixels = mythos_flag_rle_decode(packed, size);
                    if (!pixels) {
                        pixels = mythos_collapsed_decode(packed, size, static_cast<std::size_t>(g.width),
                                                         mythos_transparent);
                    }
                    in.require(pixels.has_value(), "glyph", glyphs.size(), "does not unpack");
                    g.pixels = std::move(*pixels);
                    at += block - 8;
                }
                glyphs.push_back(std::move(g));
            }
            return glyphs;
        }

        // =====================================================================
        // KotBFont: Kings of the Beach; 91 glyphs from code 0, 6 rows, 1 bit, up to 8 wide
        //
        //   u8 widths[91] | per glyph: 6 rows of a byte
        // =====================================================================
        constexpr std::string_view kotb_name = "KotBFont";
        constexpr std::size_t kotb_glyphs = 0x5B;
        constexpr int kotb_height = 6;

        void check_kotb(const reader& in) {
            in.require(in.size() == kotb_glyphs * (1 + kotb_height), "the file is", in.size(), "bytes, not",
                       kotb_glyphs * (1 + kotb_height));
            for (std::size_t i = 0; i < kotb_glyphs; ++i) {
                in.require(in.u8(i) <= 8, "glyph", i, "is wider than 8");
            }
        }

        // =====================================================================
        // TranFont: Polarware's Transylvania games; 96 glyphs of 8x8 from code 0x20, 1 bit, the
        // leftmost pixel in the lowest bit
        //
        //   u32 0x03001100 | glyphs, 8 bytes each | padding to 1,024 bytes
        //
        // The editor read on to the end of the file, 127 glyphs. The font is codes 0x20-0x7F, as
        // ScummVM's Comprehend engine reads it; the rest pads the file (in Transylvania's
        // CHARSET.GDA, zeros and one stray byte).
        // =====================================================================
        constexpr std::string_view tran_name = "TranFont";
        constexpr std::size_t tran_size = 0x400;
        constexpr std::size_t tran_glyphs = 0x60;

        void check_tran(const reader& in) {
            in.require(in.size() == tran_size, "the file is", in.size(), "bytes, not", tran_size);
            in.require(in.u32(0) == 0x03001100, "bad signature");
        }
    }

    // =========================================================================
    // Entry points
    // =========================================================================

    bool sniff_kort(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_kort(reader(d, kort_name)); });
    }

    bitmap_font load_kort(std::span<const std::uint8_t> data) {
        const reader in(data, kort_name);
        const auto layout = read_kort(in);
        std::vector<game_glyph> glyphs;
        for (std::size_t i = 0; i < kort_glyphs; ++i) {
            game_glyph g;
            g.width = in.u8(2 + i);
            g.height = layout.height;
            g.y_offset = layout.height - in.u8(2 + kort_glyphs + i);
            g.pixels = unpack(in, kort_data + i * layout.glyph_bytes, g.width, g.height, 1, bit_order::msb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = layout.height;
        return make_font(desc, 0x20, std::move(glyphs));
    }

    bool sniff_esi(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_esi(reader(d, esi_name)); });
    }

    bitmap_font load_esi(std::span<const std::uint8_t> data) {
        const reader in(data, esi_name);
        const auto layout = read_esi(in);
        auto glyph_data = std::vector<std::uint8_t>(data.begin() + static_cast<std::ptrdiff_t>(esi_data), data.end());
        for (std::size_t i = 0; i < glyph_data.size(); ++i) {
            glyph_data[i] ^= esi_key[i % esi_key.size()];
        }
        const reader glyph_reader(glyph_data, in.format());
        const auto widths = in.bytes(esi_widths, esi_slots);
        const int full_width = static_cast<int>(layout.row_bytes * 8);
        const int rows = static_cast<int>(layout.glyph_bytes / layout.row_bytes);

        // The space: slot 0x5E's width, else 2/3 of the widest
        const int space_width = widths[0x5E] != 0 ? widths[0x5E] : *std::max_element(widths.begin(), widths.end()) * 2 / 3;
        std::vector<game_glyph> glyphs{game_glyph::blank(space_width)};
        for (std::size_t i = 0; i < layout.count; ++i) {
            const auto slot = static_cast<std::size_t>(layout.shift - 1) + i;
            game_glyph g;
            g.width = full_width;
            g.height = rows;
            g.pixels = unpack(glyph_reader, (slot % layout.count) * layout.glyph_bytes, full_width, rows, 1,
                              bit_order::msb_first, layout.row_bytes);
            glyphs.push_back(g.resized(widths[slot % esi_slots], layout.height, 0));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = layout.height;
        return make_font(desc, 0x20, std::move(glyphs));
    }

    bool sniff_dot_writer(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_dot_writer(reader(d, dot_writer_name)); });
    }

    bitmap_font load_dot_writer(std::span<const std::uint8_t> data) {
        const reader in(data, dot_writer_name);
        const auto layout = read_dot_writer(in);
        const int height = layout.block_height * layout.blocks;
        const auto width = static_cast<std::size_t>(layout.width);
        std::vector<game_glyph> glyphs{game_glyph::blank(std::min<int>(in.u8(layout.widths), layout.width))};
        int lowest_ink = 0; // the lowest row with ink in any glyph
        for (std::size_t s = 1; s < layout.count; ++s) {
            game_glyph g;
            g.width = layout.width;
            g.height = height;
            g.pixels.assign(width * static_cast<std::size_t>(height), 0);
            for (int block = 0; block < layout.blocks; ++block) {
                const auto columns = in.bytes(s * layout.glyph_bytes + static_cast<std::size_t>(block) * width, width);
                for (int y = 0; y < layout.block_height; ++y) {
                    const auto bit = static_cast<unsigned>(layout.seven_bit ? y : 7 - y);
                    for (std::size_t x = 0; x < width; ++x) {
                        g.pixels[static_cast<std::size_t>(block * layout.block_height + y) * width + x] =
                            static_cast<std::uint8_t>((static_cast<unsigned>(columns[x]) >> bit) & 1u);
                    }
                }
            }
            if (const auto bottom = g.ink_bottom(0)) {
                lowest_ink = std::max(lowest_ink, *bottom - 1);
            }
            const int own_width = in.u8(layout.widths + s);
            glyphs.push_back(own_width < layout.width ? g.resized(own_width, height, 0) : std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        // The header's height, where it makes sense and leaves no ink out
        desc.cell_height = layout.usable_height > lowest_ink ? layout.usable_height : height;
        return make_font(desc, 0x20, std::move(glyphs));
    }

    bool sniff_cent(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_cent(reader(d, cent_name)); });
    }

    bitmap_font load_cent(std::span<const std::uint8_t> data) {
        const reader in(data, cent_name);
        const int height = read_cent(in);
        std::vector<game_glyph> glyphs;
        for (std::size_t i = 0; i < cent_glyphs; ++i) {
            game_glyph g;
            g.width = in.u8(i);
            g.height = height;
            g.y_offset = in.u8(cent_glyphs + i);
            g.pixels = unpack(in, cent_data + i * static_cast<std::size_t>(height), g.width, height, 1,
                              bit_order::msb_first, 1);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = height;
        desc.gap = 1;
        return make_font(desc, 0x20, std::move(glyphs));
    }

    bool sniff_emo(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_emo(reader(d, emo_name)); });
    }

    bitmap_font load_emo(std::span<const std::uint8_t> data) {
        const reader in(data, emo_name);
        const auto unpacked = read_emo(in);
        const reader images(std::span<const std::uint8_t>(unpacked).subspan(emo_data), in.format());
        std::vector<game_glyph> glyphs;
        for (std::size_t c = 0; c < emo_codes; ++c) {
            const int width = unpacked[0x100 + c];
            if (c == 0x20) {
                glyphs.push_back(game_glyph::blank(unpacked[0x1FF]));
            } else if (width == 0) {
                glyphs.emplace_back();
            } else {
                game_glyph g;
                g.width = emo_side;
                g.height = emo_side;
                g.pixels = unpack(images, unpacked[c] * emo_image, emo_side, emo_side, 8, bit_order::msb_first);
                glyphs.push_back(g.resized(width, emo_side, 0));
            }
        }
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = 8;
        desc.cell_height = emo_side;
        return make_font(desc, 0, std::move(glyphs));
    }

    bool sniff_mythos(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_mythos(reader(d, mythos_name)); });
    }

    bitmap_font load_mythos(std::span<const std::uint8_t> data) {
        const reader in(data, mythos_name);
        auto read = read_mythos(in);
        int cell_height = 0;
        for (const auto& g : read) {
            cell_height = std::max(cell_height, g.height);
        }
        std::vector<game_glyph> glyphs{game_glyph::blank(4)};
        std::move(read.begin(), read.end(), std::back_inserter(glyphs));
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = 8;
        desc.transparent = mythos_transparent;
        desc.cell_height = cell_height;
        desc.gap = 1;
        return make_font(desc, 0x20, std::move(glyphs));
    }

    bool sniff_kotb(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { check_kotb(reader(d, kotb_name)); });
    }

    bitmap_font load_kotb(std::span<const std::uint8_t> data) {
        const reader in(data, kotb_name);
        check_kotb(in);
        std::vector<game_glyph> glyphs;
        for (std::size_t i = 0; i < kotb_glyphs; ++i) {
            game_glyph g;
            g.width = in.u8(i);
            g.height = kotb_height;
            g.pixels = unpack(in, kotb_glyphs + i * kotb_height, g.width, kotb_height, 1, bit_order::msb_first, 1);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = kotb_height;
        return make_font(desc, 0, std::move(glyphs));
    }

    bool sniff_tran(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { check_tran(reader(d, tran_name)); });
    }

    bitmap_font load_tran(std::span<const std::uint8_t> data) {
        const reader in(data, tran_name);
        check_tran(in);
        std::vector<game_glyph> glyphs;
        for (std::size_t i = 0; i < tran_glyphs; ++i) {
            game_glyph g;
            g.width = 8;
            g.height = 8;
            g.pixels = unpack(in, 4 + i * 8, 8, 8, 1, bit_order::lsb_first);
            glyphs.push_back(std::move(g));
        }
        font_desc desc;
        desc.name = in.format();
        desc.cell_height = 8;
        return make_font(desc, 0x20, std::move(glyphs));
    }
}
