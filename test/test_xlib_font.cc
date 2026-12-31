//
// Created by igor on 31/12/2026.
//
// XLIB's fonts: the decoder on hand-made files and on the nine built-in ones.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>
#include <onyx_font/xlib_font.hh>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

using namespace onyx_font;

namespace {
    const bitmap_font_decoder& xlib() {
        const auto* dec = font_registry::instance().find_bitmap_decoder("xlib");
        REQUIRE(dec != nullptr);
        return *dec;
    }

    /// Row y of glyph @p code as text, '#' for ink, over the glyph's width
    std::string row(const bitmap_font& font, char32_t code, int y) {
        const bitmap_view glyph = font.get_glyph(code);
        std::string out;
        for (int x = 0; x < glyph.width(); ++x) {
            out += glyph.pixel(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y)) ? '#' : '.';
        }
        return out;
    }

    /// How far the pen moves past @p code
    int advance(const bitmap_font& font, char32_t code) {
        const glyph_spacing& s = font.get_spacing(code);
        return s.a_space.value_or(0) + s.b_space.value_or(0) + s.c_space.value_or(0);
    }

    /// The row under @p code's lowest ink
    int below_ink(const bitmap_font& font, char32_t code) {
        const bitmap_view glyph = font.get_glyph(code);
        int below = 0;
        for (int y = 0; y < glyph.height(); ++y) {
            for (int x = 0; x < glyph.width(); ++x) {
                if (glyph.pixel(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y))) {
                    below = y + 1;
                }
            }
        }
        return below;
    }

    struct built_in {
        const bitmap_font& (*font)();
        std::span<const std::uint8_t> (*file)();
        const char* name;
        int rows;
        char32_t first;
        char32_t last;
        int ascent;
    };

    const std::vector<built_in>& built_ins() {
        static const std::vector<built_in> fonts{
            {xlib_font_tiny4, xlib_font_tiny4_file, "TINY4", 4, 32, 127, 4},
            {xlib_font_smalthin, xlib_font_smalthin_file, "SMALTHIN", 6, 32, 127, 5},
            {xlib_font_fixed6x8, xlib_font_fixed6x8_file, "FIXED6X8", 8, 30, 127, 7},
            {xlib_font_var6x8, xlib_font_var6x8_file, "VAR6X8", 8, 30, 126, 7},
            {xlib_font_crisp6x9, xlib_font_crisp6x9_file, "CRISP6X9", 9, 32, 127, 7},
            {xlib_font_varswisl, xlib_font_varswisl_file, "VARSWISL", 9, 32, 127, 7},
            {xlib_font_varswisb, xlib_font_varswisb_file, "VARSWISB", 9, 32, 127, 7},
            {xlib_font_modernb, xlib_font_modernb_file, "MODERNB", 10, 32, 127, 8},
            {xlib_font_timpani, xlib_font_timpani_file, "TIMPANI", 11, 32, 127, 9},
        };
        return fonts;
    }
}

TEST_SUITE("xlib fonts") {
    TEST_CASE("a fixed font: glyphs of a byte a row from the first code, pixel 0 in bit 0, each the width") {
        // first code 'A', 2 rows, 3 wide: A is .#. / #.#, B is ##. / ###; XLIB keeps only the
        // first code's low byte
        const std::vector<std::uint8_t> data{0x41, 0x01, 2, 3, 0x02, 0x05, 0x03, 0x07};
        CHECK(xlib().sniff(data));
        const bitmap_font font = xlib().load(data, 0);
        CHECK(font.get_name() == "XLIB font");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_metrics().pixel_height == 2);
        CHECK(font.has_glyph(U'A'));
        CHECK(font.has_glyph(U'B'));
        CHECK_FALSE(font.has_glyph(U'C'));
        CHECK(row(font, U'A', 0) == ".#.");
        CHECK(row(font, U'A', 1) == "#.#");
        CHECK(row(font, U'B', 0) == "##.");
        CHECK(row(font, U'B', 1) == "###");
        CHECK(advance(font, U'A') == 3);
        // a byte's full 8 pixels, bit 7 the rightmost
        const bitmap_font wide = xlib().load(std::vector<std::uint8_t>{0x41, 0x00, 1, 8, 0x81}, 0);
        CHECK(row(wide, U'A', 0) == "#......#");
        CHECK(advance(wide, U'A') == 8);
    }

    TEST_CASE("a proportional font: each glyph's rows followed by its width; ink past it is kept") {
        // first code 'a', 2 rows, width 0: a is 2 wide; b is 1 wide with ink 3 wide
        const std::vector<std::uint8_t> data{0x61, 0x00, 2, 0, 0x01, 0x03, 2, 0x04, 0x01, 1};
        const bitmap_font font = xlib().load(data, 0);
        CHECK(row(font, U'a', 0) == "#.");
        CHECK(row(font, U'a', 1) == "##");
        CHECK(advance(font, U'a') == 2);
        CHECK(row(font, U'b', 0) == "..#");
        CHECK(row(font, U'b', 1) == "#..");
        CHECK(advance(font, U'b') == 1);
    }

    TEST_CASE("files that are not XLIB fonts are refused, and sizes alone never pick the decoder") {
        // no glyph
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0x20, 0x00, 8, 6}));
        // no rows
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0x20, 0x00, 0, 6, 0x00}));
        // wider than a byte
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0x20, 0x00, 1, 9, 0x00}));
        // a part of a glyph
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0x20, 0x00, 2, 6, 0x00, 0x00, 0x00}));
        // past code 255
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0xFF, 0x00, 1, 6, 0x00, 0x00}));
        // a proportional glyph wider than a byte
        CHECK_FALSE(xlib().sniff(std::vector<std::uint8_t>{0x20, 0x00, 1, 0, 0x00, 9}));
        CHECK_THROWS((void)xlib().load(std::vector<std::uint8_t>{0x20, 0x00, 1, 0, 0x00, 9}, 0));
        CHECK_FALSE(xlib().auto_detect());
        const auto* detected = font_registry::instance().find_bitmap_decoder(xlib_font_tiny4_file());
        CHECK((detected == nullptr || detected->name() != "xlib"));
    }

    TEST_CASE("the nine built-in fonts: their names, rows, codes and baselines, under their capitals") {
        for (const built_in& b : built_ins()) {
            CAPTURE(b.name);
            const bitmap_font& font = b.font();
            CHECK(font.get_name() == b.name);
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_metrics().pixel_height == b.rows);
            CHECK(font.get_first_char() == b.first);
            CHECK(font.get_last_char() == b.last);
            CHECK(font.get_metrics().ascent == b.ascent);
            CHECK(below_ink(font, U'H') == b.ascent);
            CHECK(xlib().sniff(b.file()));
        }
        CHECK(xlib_font_tiny4_file().size() == 484);
        CHECK(xlib_font_timpani_file().size() == 1156);
        // FIXED6X8's widest glyph is its house, 7 pixels of ink; the others are 6
        CHECK(xlib_font_fixed6x8().get_metrics().max_width == 7);
        CHECK(xlib_font_fixed6x8().get_metrics().avg_width == 6);
    }

    TEST_CASE("FIXED6X8 draws its A and its arrows, and its house past its 6 pixels, as XLIB did") {
        const bitmap_font& font = xlib_font_fixed6x8();
        CHECK(row(font, U'A', 0) == "..#...");
        CHECK(row(font, U'A', 1) == ".#.#..");
        CHECK(row(font, U'A', 4) == "#####.");
        CHECK(row(font, U'A', 7) == "......");
        CHECK(advance(font, U'A') == 6);
        CHECK(row(font, 30, 4) == "######");
        CHECK(row(font, 31, 2) == "######");
        CHECK(font.get_glyph(127).width() == 7);
        CHECK(row(font, 127, 6) == "#######");
        CHECK(advance(font, 127) == 6);
    }

    TEST_CASE("the proportional built-ins move by each glyph's own width") {
        // TINY4: H is 6 wide, i 2; TIMPANI: H 7, i 2
        CHECK(advance(xlib_font_tiny4(), U'H') == 6);
        CHECK(advance(xlib_font_tiny4(), U'i') == 2);
        CHECK(row(xlib_font_tiny4(), U'H', 1) == ".#####");
        CHECK(advance(xlib_font_timpani(), U'H') == 7);
        CHECK(row(xlib_font_timpani(), U'H', 4) == ".######");
    }
}
