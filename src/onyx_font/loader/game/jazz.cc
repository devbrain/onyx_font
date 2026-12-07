//
// Created by igor on 06/12/2026.
//
// Jazz Jackrabbit fonts (ported from Nyerguds' Westwood Font Editor 1.15, WTFPL: FontFileJazz,
// FontFileJazzC).
//

#include "loader/game/decompress.hh"
#include "loader/game/formats.hh"
#include "loader/game/game_font.hh"

#include <array>
#include <map>
#include <vector>

namespace onyx_font::internal::game {
    namespace {
        // A font of glyphs for the codes a table names, and a space
        bitmap_font jazz_font(font_desc desc, std::span<const std::uint8_t> table, std::vector<game_glyph> glyphs,
                              const std::vector<bool>& present, game_glyph space) {
            std::vector<code_glyph> codes;
            std::vector<game_glyph> kept;
            for (std::size_t i = 0; i < glyphs.size(); ++i) {
                // Codes below 0x20 mark unused entries
                if (present[i] && table[i] >= 0x20 && table[i] != 0x20) {
                    codes.push_back({table[i], static_cast<std::uint32_t>(kept.size())});
                    kept.push_back(std::move(glyphs[i]));
                }
            }
            codes.push_back({U' ', static_cast<std::uint32_t>(kept.size())});
            kept.push_back(std::move(space));
            desc.encoding = charset::cp437;
            return make_font(desc, std::move(codes), std::move(kept));
        }

        // =====================================================================
        // JazzFnt: Jazz Jackrabbit's fonts, unpacked; 8 bits in Mode X planes, 0xFE transparent
        //
        //   u16 glyphs | per glyph: u16 width / 4 | u16 height | u16 plane bytes (width / 4 x height)
        //   | u16 0 | 4 planes
        //
        // Glyph i shows code jazz_codes[i]; the space is 2/3 of the most common width.
        // =====================================================================
        constexpr std::string_view jazz_name = "JazzFnt";
        constexpr std::uint8_t jazz_transparent = 0xFE;
        constexpr std::array<std::uint8_t, 0x25> jazz_codes{
            0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50,
            0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35,
            0x36, 0x37, 0x38, 0x39, 0x25};

        std::vector<game_glyph> read_jazz(const reader& in) {
            const std::size_t count = in.u16(0);
            in.require(count > 0 && count <= jazz_codes.size(), "the font has", count, "glyphs, not 1 to",
                       jazz_codes.size());
            std::vector<game_glyph> glyphs;
            std::size_t at = 2;
            for (std::size_t i = 0; i < count; ++i) {
                const std::size_t quarter = in.u16(at);
                const std::size_t height = in.u16(at + 2);
                const std::size_t plane = in.u16(at + 4);
                in.require(quarter * height == plane, "glyph", i, "has", plane, "bytes a plane for", quarter * 4, "x",
                           height);
                in.require(in.u16(at + 6) == 0, "glyph", i, "has its reserved bytes set");
                at += 8;
                const auto planes = in.bytes(at, plane * 4);
                at += plane * 4;
                game_glyph g;
                g.width = static_cast<int>(quarter * 4);
                g.height = static_cast<int>(height);
                g.pixels.resize(plane * 4);
                for (std::size_t j = 0; j < 4; ++j) {
                    for (std::size_t k = 0; k < plane; ++k) {
                        g.pixels[k * 4 + j] = planes[j * plane + k];
                    }
                }
                glyphs.push_back(std::move(g));
            }
            return glyphs;
        }

        // =====================================================================
        // JazzFntC: Jazz Jackrabbit's fonts, packed; 8 bits, 0 transparent
        //
        //   "Digital Dimensions" | 0x1A | u8 space width | u8 line height | u16 0
        //   | per glyph: u16 unpacked size (0: none) | u16 packed size | Jazz RLE of u16 width, u16 height,
        //     pixels
        //
        // Glyph i shows code jazz_c_codes[i] (below 0x20: unused); the data may end before the table.
        // The line height is how far the game moves down a line; it is often less than the tallest
        // glyph, so it is no baseline, and the font's baseline comes from its glyphs' ink.
        // =====================================================================
        constexpr std::string_view jazz_c_name = "JazzFntC";
        constexpr std::string_view jazz_c_tag = "Digital Dimensions";
        constexpr std::size_t jazz_c_header = 0x17;
        constexpr std::array<std::uint8_t, 0x7F> jazz_c_codes{
            0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50,
            0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
            0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76,
            0x77, 0x78, 0x79, 0x7A, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x5B, 0x5D,
            0x3C, 0x3E, 0x81, 0x80, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D,
            0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x9A, 0x97, 0x98, 0x99, 0x9B, 0xA0, 0xA1,
            0xA2, 0xA3, 0xA4, 0xA5, 0x2C, 0x2E, 0x3F, 0x2D, 0x2B, 0x3D, 0x21, 0x23, 0x25, 0x26, 0x28, 0x29,
            0x3B, 0x3A, 0x27, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20};

        struct jazz_c_font {
            int space_width = 0;
            std::vector<game_glyph> glyphs; // one per table entry read
            std::vector<bool> present;      // entries with a glyph
        };

        jazz_c_font read_jazz_c(const reader& in) {
            in.require(in.size() >= jazz_c_header, "the file is too short for the header");
            in.require(std::equal(jazz_c_tag.begin(), jazz_c_tag.end(), in.data().begin(),
                                  [](char c, std::uint8_t b) { return static_cast<std::uint8_t>(c) == b; }),
                       "no \"Digital Dimensions\" signature");
            in.require(in.u8(0x12) == 0x1A && in.u16(0x15) == 0, "bad header");
            jazz_c_font font;
            font.space_width = in.u8(0x13);
            std::size_t at = jazz_c_header;
            for (std::size_t i = 0; i < jazz_c_codes.size() && at != in.size(); ++i) {
                const std::size_t unpacked_size = in.u16(at);
                at += 2;
                if (unpacked_size == 0) {
                    font.glyphs.emplace_back();
                    font.present.push_back(false);
                    continue;
                }
                const std::size_t packed_size = in.u16(at);
                const reader packed(in.bytes(at + 2, packed_size), in.format());
                at += 2 + packed_size;
                in.require(unpacked_size >= 4, "glyph", i, "unpacks to", unpacked_size, "bytes");
                const auto data = jazz_rle_decode(packed, unpacked_size);
                const reader unpacked(data, in.format());
                game_glyph g;
                g.width = unpacked.u16(0);
                g.height = unpacked.u16(2);
                in.require(static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height) == unpacked_size - 4,
                           "glyph", i, "is", g.width, "x", g.height, "in", unpacked_size - 4, "bytes");
                g.pixels.assign(data.begin() + 4, data.end());
                font.glyphs.push_back(std::move(g));
                font.present.push_back(true);
            }
            return font;
        }
    }

    bool sniff_jazz(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_jazz(reader(d, jazz_name)); });
    }

    bitmap_font load_jazz(std::span<const std::uint8_t> data) {
        const reader in(data, jazz_name);
        auto glyphs = read_jazz(in);
        // The space: 2/3 of the most common width, the wider on a tie
        std::map<int, int> widths;
        int cell_height = 0;
        for (const auto& g : glyphs) {
            if (g.width != 0) {
                ++widths[g.width];
            }
            cell_height = std::max(cell_height, g.height);
        }
        int common = 0;
        int seen = 0;
        for (auto it = widths.rbegin(); it != widths.rend(); ++it) {
            if (it->second > seen) {
                seen = it->second;
                common = it->first;
            }
        }
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = 8;
        desc.transparent = jazz_transparent;
        desc.cell_height = cell_height;
        const std::vector<bool> present(glyphs.size(), true);
        return jazz_font(desc, jazz_codes, std::move(glyphs), present, game_glyph::blank(common * 2 / 3));
    }

    bool sniff_jazz_c(std::span<const std::uint8_t> data) noexcept {
        return accepts(data, [](std::span<const std::uint8_t> d) { (void)read_jazz_c(reader(d, jazz_c_name)); });
    }

    bitmap_font load_jazz_c(std::span<const std::uint8_t> data) {
        const reader in(data, jazz_c_name);
        auto font = read_jazz_c(in);
        int cell_height = 0;
        for (const auto& g : font.glyphs) {
            cell_height = std::max(cell_height, g.height);
        }
        // The space's own glyph if it has a size, else a blank of the header's width
        auto space = game_glyph::blank(font.space_width);
        const auto space_entry = jazz_c_codes.size() - 1;
        if (space_entry < font.glyphs.size() && font.present[space_entry]
            && (font.glyphs[space_entry].width != 0 || font.glyphs[space_entry].height != 0)) {
            space = font.glyphs[space_entry];
        }
        font_desc desc;
        desc.name = in.format();
        desc.bits_per_pixel = 8;
        desc.cell_height = cell_height;
        return jazz_font(desc, jazz_c_codes, std::move(font.glyphs), font.present, std::move(space));
    }
}
