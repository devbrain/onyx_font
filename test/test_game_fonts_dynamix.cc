//
// Created by igor on 06/12/2026.
//
// Dynamix fonts, read from files laid out as Westwood Font Editor writes them.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>

#include "game_font_writers_dynamix.hh"

using namespace onyx_font;
using namespace onyx_font::test::game;

namespace {
    const bitmap_font_decoder& decoder(std::string_view name) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(name);
        REQUIRE(dec != nullptr);
        return *dec;
    }

    std::string_view detected(const std::vector<std::uint8_t>& data) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(data);
        return dec ? dec->name() : std::string_view{"none"};
    }

    // n symbols of the given widths (cycled), all `height` rows, values 1..top
    std::vector<symbol> symbols(std::size_t n, unsigned top, std::initializer_list<int> widths, int height,
                                unsigned seed = 0) {
        std::vector<symbol> out;
        for (std::size_t i = 0; out.size() < n; ++i) {
            const int w = *(widths.begin() + static_cast<std::ptrdiff_t>(i % widths.size()));
            out.push_back(make_symbol(w, height, 0, top, seed + static_cast<unsigned>(i)));
        }
        return out;
    }

    // Symbols of pseudo-random bits: little for LZW to share, so the dictionary fills
    std::vector<symbol> noise(std::size_t n, int width, int height) {
        std::uint32_t state = 12345;
        std::vector<symbol> out(n);
        for (auto& s : out) {
            s.width = width;
            s.height = height;
            s.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
            for (auto& p : s.pixels) {
                state = state * 1103515245u + 12345u;
                p = static_cast<std::uint8_t>((state >> 16) & 1u);
            }
        }
        return out;
    }

    // The symbol with `rows` more rows of transparency below it
    symbol padded(symbol s, int rows) {
        s.pixels.resize(s.pixels.size() + static_cast<std::size_t>(rows * s.width), 0);
        s.height += rows;
        return s;
    }

    void check_glyphs(const bitmap_font& font, char32_t first, const std::vector<symbol>& syms, int rows) {
        for (std::size_t i = 0; i < syms.size(); ++i) {
            check_glyph(font, first + static_cast<char32_t>(i), syms[i], rows);
        }
    }
}

TEST_SUITE("game fonts: Dynamix") {
    TEST_CASE("DYN v1a / v1b: 96 glyphs of 8 pixels from code 0x20, 1 bit kept in 2 or 4 bits") {
        const auto syms = symbols(0x60, 1, {8}, 7);
        for (const int bits : {2, 4}) {
            CAPTURE(bits);
            const auto name = bits == 2 ? "dyn_v1a" : "dyn_v1b";
            const auto data = write_dyn_v1(syms, 7, bits);
            CHECK(detected(data) == name);
            const auto font = decoder(name).load(data);
            CHECK(font.get_name() == (bits == 2 ? "DYN v1a" : "DYN v1b"));
            CHECK(font.get_bits_per_pixel() == 1);
            CHECK(font.get_first_char() == 0x20);
            CHECK(font.get_last_char() == 0x7F);
            CHECK(font.get_metrics().pixel_height == 7);
            check_glyphs(font, 0x20, syms, 7);

            // Values other than 0 and all bits set are not this format
            auto other = data;
            other[5] = 0x40;
            CHECK_FALSE(decoder(name).sniff(other));
            CHECK_THROWS((void)decoder(name).load(other));
            // Neither is a size that is not whole rows
            CHECK_FALSE(decoder(name).sniff(std::vector<std::uint8_t>(data.begin(), data.end() - 1)));
        }
    }

    TEST_CASE("DYN v2: glyphs of one size from a first code; v3 wraps it in an FNT: chunk") {
        const auto syms = symbols(60, 1, {10}, 9);
        for (const bool v3 : {false, true}) {
            CAPTURE(v3);
            const auto name = v3 ? "dyn_v3" : "dyn_v2";
            const auto data = write_dyn_v2(syms, 10, 9, 0x21, v3);
            CHECK(detected(data) == name);
            const auto font = decoder(name).load(data);
            CHECK(font.get_name() == (v3 ? "DYN v3" : "DYN v2"));
            CHECK(font.get_first_char() == 0x21);
            CHECK(font.get_last_char() == 0x21 + 59);
            CHECK(font.get_metrics().pixel_height == 9);
            check_glyphs(font, 0x21, syms, 9);
        }
    }

    TEST_CASE("DYN v2 / v3 refuse a size not the header's, the high bit, codes past 255") {
        const auto syms = symbols(4, 1, {6}, 5);
        auto v2 = write_dyn_v2(syms, 6, 5, 0x30, false);
        CHECK(decoder("dyn_v2").sniff(v2));
        auto longer = v2;
        longer.push_back(0);
        CHECK_FALSE(decoder("dyn_v2").sniff(longer));
        auto high = v2;
        high[0] = 0x86;
        CHECK_FALSE(decoder("dyn_v2").sniff(high));
        auto past = v2;
        past[2] = 0xFE; // 4 glyphs from 0xFE
        CHECK_FALSE(decoder("dyn_v2").sniff(past));

        auto v3 = write_dyn_v2(syms, 6, 5, 0x30, true);
        v3[4] = 0; // the chunk size
        CHECK_FALSE(decoder("dyn_v3").sniff(v3));
    }

    TEST_CASE("DYN v4: glyphs of their own widths, unpacked, RLE or LZW") {
        auto syms = symbols(90, 1, {5, 9, 3, 0, 12}, 11);
        syms[7] = syms[2];
        for (const auto packing : {dyn_packing::none, dyn_packing::rle, dyn_packing::lzw}) {
            for (const bool optimise : {false, true}) {
                CAPTURE(static_cast<int>(packing));
                CAPTURE(optimise);
                const auto data = write_dyn_v4v5(syms, 0x20, 12, 11, 9, packing, false, optimise);
                CHECK(detected(data) == "dyn_v4");
                const auto font = decoder("dyn_v4").load(data);
                CHECK(font.get_name() == "DYN v4");
                CHECK(font.get_bits_per_pixel() == 1);
                CHECK(font.get_first_char() == 0x20);
                CHECK(font.get_last_char() == 0x20 + 89);
                CHECK(font.get_metrics().pixel_height == 11);
                CHECK(font.get_metrics().ascent == 11); // the glyphs' ink ends on their last row
                check_glyphs(font, 0x20, syms, 11);
            }
        }
    }

    TEST_CASE("DYN v4 and v5: the baseline from the ink; byte 0x0B, the editor's baseline, moves nothing") {
        // Ink ending on row 7 of 10
        std::vector<symbol> syms;
        for (unsigned i = 0; i < 0x60; ++i) {
            syms.push_back(padded(make_symbol(6, 7, 0, 1, i), 3));
        }
        for (const int byte_0b : {0, 3, 7, 9}) {
            CAPTURE(byte_0b);
            CHECK(decoder("dyn_v4")
                      .load(write_dyn_v4v5(syms, 0x20, 6, 10, byte_0b, dyn_packing::none, false, false))
                      .get_metrics()
                      .ascent
                  == 7);
            CHECK(decoder("dyn_v5")
                      .load(write_dyn_v4v5(syms, 0x20, 6, 10, byte_0b, dyn_packing::none, true, false))
                      .get_metrics()
                      .ascent
                  == 7);
        }
    }

    TEST_CASE("DYN v4: hand-packed RLE and LZW") {
        // One glyph 8 wide, 3 rows of ink: offset 0, width 8, rows FF FF FF
        const auto file = [](unsigned packing, std::vector<std::uint8_t> packed) {
            std::vector<std::uint8_t> out(0x15, 0);
            put_tag(out, 0, "FNT:");
            put_u32(out, 4, static_cast<std::uint32_t>(0x0D + packed.size()));
            out[0x08] = 0xFF;
            out[0x09] = 8;
            out[0x0A] = 3;
            out[0x0C] = 'A';
            out[0x0D] = 1;
            put_u16(out, 0x0E, 6);
            out[0x10] = static_cast<std::uint8_t>(packing);
            put_u32(out, 0x11, 6);
            out.insert(out.end(), packed.begin(), packed.end());
            return out;
        };
        const symbol block{8, 3, 0, std::vector<std::uint8_t>(24, 1)};
        // RLE: copy 3 bytes, then FF three times
        check_glyph(decoder("dyn_v4").load(file(1, {0x03, 0x00, 0x00, 0x08, 0x83, 0xFF})), U'A', block, 3);
        // LZW, 9-bit codes 00 00 08 FF 104: the last is the entry being made (FF FF)
        check_glyph(decoder("dyn_v4").load(file(2, {0x00, 0x00, 0x20, 0xF8, 0x47, 0x10})), U'A', block, 3);
        // A code past the entry being made is no LZW
        CHECK_THROWS((void)decoder("dyn_v4").load(file(2, {0x00, 0x00, 0x20, 0xF8, 0x57, 0x10})));
        // An RLE run of nothing
        CHECK_THROWS((void)decoder("dyn_v4").load(file(1, {0x03, 0x00, 0x00, 0x08, 0x80, 0xFF})));
    }

    TEST_CASE("DYN v4 LZW: the dictionary fills, codes grow to 12 bits, resets pad their block") {
        const auto syms = noise(200, 24, 60); // 200 x 3 x 60 bytes of noise
        for (const std::size_t reset_after : {std::size_t{0}, std::size_t{1}, std::size_t{300}, std::size_t{1000}}) {
            CAPTURE(reset_after);
            const auto data = write_dyn_v4v5(syms, 0x20, 24, 60, 50, dyn_packing::lzw, false, false, reset_after);
            const auto font = decoder("dyn_v4").load(data);
            check_glyphs(font, 0x20, syms, 60);
        }
    }

    TEST_CASE("DYN v4 refuses packed data that ends early, an unknown packing, a glyph wider than the font") {
        const auto syms = symbols(30, 1, {7}, 6);
        for (const auto packing : {dyn_packing::none, dyn_packing::rle, dyn_packing::lzw}) {
            CAPTURE(static_cast<int>(packing));
            auto data = write_dyn_v4v5(syms, 0x20, 7, 6, 0, packing, false, false);
            CHECK(decoder("dyn_v4").sniff(data));
            data.resize(data.size() - 3);
            put_u32(data, 4, static_cast<std::uint32_t>(data.size() - 8));
            CHECK_FALSE(decoder("dyn_v4").sniff(data));
            CHECK_THROWS((void)decoder("dyn_v4").load(data));
        }
        auto data = write_dyn_v4v5(syms, 0x20, 7, 6, 0, dyn_packing::none, false, false);
        auto unknown = data;
        unknown[0x10] = 3;
        CHECK_FALSE(decoder("dyn_v4").sniff(unknown));
        auto narrow = data;
        narrow[0x09] = 6;
        CHECK_FALSE(decoder("dyn_v4").sniff(narrow));
        auto v5 = data;
        v5[0x08] = 0xFD; // a v5 marker on 1-bit data
        CHECK_FALSE(decoder("dyn_v4").sniff(v5));
    }

    TEST_CASE("DYN v5: the v4 layout with 8-bit glyphs") {
        auto syms = symbols(40, 255, {4, 8, 6}, 10);
        syms[3] = syms[1];
        for (const auto packing : {dyn_packing::none, dyn_packing::rle, dyn_packing::lzw}) {
            CAPTURE(static_cast<int>(packing));
            const auto data = write_dyn_v4v5(syms, 0x30, 8, 10, 7, packing, true, true);
            CHECK(detected(data) == "dyn_v5");
            const auto font = decoder("dyn_v5").load(data);
            CHECK(font.get_name() == "DYN v5");
            CHECK(font.get_bits_per_pixel() == 8);
            CHECK(font.get_first_char() == 0x30);
            CHECK(font.get_metrics().ascent == 10); // the glyphs' ink ends on their last row
            check_glyphs(font, 0x30, syms, 10);
        }
    }

    TEST_CASE("DYN v6: glyphs of their own widths at offsets in the header, 8 bits (flags 3) or 1 (flags 1)") {
        for (const unsigned flags : {3u, 1u}) {
            CAPTURE(flags);
            const bool byte_pixels = flags == 3u;
            auto syms = symbols(70, byte_pixels ? 255 : 1, {3, 0, 9, 5}, 12);
            syms[10] = syms[2];
            for (const bool optimise : {false, true}) {
                CAPTURE(optimise);
                const auto data = write_dyn_v6(syms, 0x20, 9, 12, flags, 10, optimise);
                CHECK(detected(data) == "dyn_v6");
                const auto font = decoder("dyn_v6").load(data);
                CHECK(font.get_name() == "DYN v6");
                CHECK(font.get_bits_per_pixel() == (byte_pixels ? 8 : 1));
                CHECK(font.get_first_char() == 0x20);
                CHECK(font.get_last_char() == 0x20 + 69);
                CHECK(font.get_metrics().pixel_height == 12);
                check_glyphs(font, 0x20, syms, 12);
            }
        }
        auto data = write_dyn_v6(symbols(70, 255, {3, 0, 9, 5}, 12), 0x20, 9, 12, 3, 10, false);
        auto wider = data;
        wider[0x18] = 8; // glyph 2 is 9 wide
        CHECK_FALSE(decoder("dyn_v6").sniff(wider));
        auto past = data;
        put_u32(past, 0x10, static_cast<std::uint32_t>(data.size())); // glyph data past the end
        CHECK_FALSE(decoder("dyn_v6").sniff(past));
        auto flags = data;
        flags[0x14] = 4; // no such flag
        CHECK_FALSE(decoder("dyn_v6").sniff(flags));
    }

    TEST_CASE("DYN v6: glyphs of the font's width one after another, 8 bits (flags 2) or 1 (flags 0)") {
        for (const unsigned flags : {2u, 0u}) {
            CAPTURE(flags);
            const bool byte_pixels = flags == 2u;
            const auto syms = symbols(40, byte_pixels ? 255 : 1, {11}, 9);
            const auto data = write_dyn_v6(syms, 0x30, 11, 9, flags, 0, false);
            CHECK(detected(data) == "dyn_v6");
            const auto font = decoder("dyn_v6").load(data);
            CHECK(font.get_bits_per_pixel() == (byte_pixels ? 8 : 1));
            CHECK(font.get_first_char() == 0x30);
            CHECK(font.get_last_char() == 0x30 + 39);
            check_glyphs(font, 0x30, syms, 9);

            // The offsets and widths are not read: anywhere, even past the end
            auto tables = data;
            put_u32(tables, 0x08, 0xFFFF);
            put_u32(tables, 0x0C, 0xFFFF);
            check_glyphs(decoder("dyn_v6").load(tables), 0x30, syms, 9);

            auto short_by_one = data;
            short_by_one.pop_back();
            put_u32(short_by_one, 4, static_cast<std::uint32_t>(short_by_one.size() - 8));
            CHECK_FALSE(decoder("dyn_v6").sniff(short_by_one));
        }
    }

    TEST_CASE("DYN v6: the baseline from the ink; byte 0x15, the underline row, moves nothing") {
        std::vector<symbol> syms;
        for (unsigned i = 0; i < 0x60; ++i) {
            syms.push_back(padded(make_symbol(5, 8, 0, 255, i), 4)); // ink ending on row 8 of 12
        }
        for (const int underline : {0, 7, 9, 11}) {
            CAPTURE(underline);
            CHECK(decoder("dyn_v6").load(write_dyn_v6(syms, 0x20, 5, 12, 3, underline, false)).get_metrics().ascent
                  == 8);
        }
    }

    TEST_CASE("DYN SQ5: Sierra's font resource; glyphs of their own sizes, the line height the cell's") {
        std::vector<symbol> syms;
        for (int i = 0; i < 128; ++i) {
            syms.push_back(make_symbol(3 + i % 7, 4 + i % 6, 0, 1, static_cast<unsigned>(i)));
        }
        syms[66] = syms[65];
        for (const std::uint8_t pad : {std::uint8_t{0x20}, std::uint8_t{0}, std::uint8_t{5}}) {
            CAPTURE(static_cast<int>(pad));
            const auto data = write_dyn_sq5(syms, 11, pad == 0x20, pad);
            CHECK(detected(data) == "dyn_sq5");
            const auto font = decoder("dyn_sq5").load(data);
            CHECK(font.get_name() == "DYN SQ5");
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_first_char() == 0);
            CHECK(font.get_last_char() == 127);
            CHECK(font.get_metrics().pixel_height == 11);
            check_glyphs(font, 0, syms, 11);
        }
        // Glyphs taller than the line height make the cell taller
        CHECK(decoder("dyn_sq5").load(write_dyn_sq5(syms, 6, false)).get_metrics().pixel_height == 9);

        auto data = write_dyn_sq5(syms, 11, false);
        auto other = data;
        other[0] = 0x80;
        CHECK_FALSE(decoder("dyn_sq5").sniff(other));
        CHECK_FALSE(decoder("dyn_sq5").sniff(std::vector<std::uint8_t>(data.begin(), data.end() - 1)));
    }
}
