//
// Created by igor on 02/01/2027.
//
// Cyest Graph's fonts: each one against its bytes, and the spacing its OutTextXY drew with.
//

#include <doctest/doctest.h>

#include <onyx_font/cygraph_font.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using namespace onyx_font;

namespace {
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

    struct built_in {
        cygraph_face face;
        const char* name;
        int width;
        int rows;
    };

    const std::vector<built_in>& built_ins() {
        static const std::vector<built_in> fonts{
            {cygraph_face::alps10, "Alps10Font", 8, 10},
            {cygraph_face::georgian, "Georgianfont", 8, 14},
            {cygraph_face::alps7, "Alps7Font", 8, 7},
            {cygraph_face::alps8, "Alps8Font", 8, 8},
            {cygraph_face::alps9, "Alps9Font", 8, 9},
            {cygraph_face::antique, "Antiquefont", 8, 14},
            {cygraph_face::font36, "Font36", 8, 11},
            {cygraph_face::courier, "Courierfont", 8, 14},
            {cygraph_face::blcksnsf, "Blcksnsffont", 8, 10},
            {cygraph_face::block, "Blockfont", 8, 14},
            {cygraph_face::lcd, "Lcdfont", 8, 14},
            {cygraph_face::bold, "Boldfont", 8, 14},
            {cygraph_face::alps11, "Alps11Font", 8, 11},
            {cygraph_face::bigserif, "Bigseriffont", 8, 14},
            {cygraph_face::modern, "Modernfont", 8, 16},
            {cygraph_face::ocr, "Ocrfont", 8, 14},
            {cygraph_face::cntdown, "Cntdownfont", 8, 14},
            {cygraph_face::computer, "Computerfont", 8, 14},
            {cygraph_face::future, "Futurefont", 8, 14},
            {cygraph_face::gaelic, "Gaelicfont", 8, 14},
            {cygraph_face::font44, "Font44", 8, 9},
            {cygraph_face::font8x10, "Font8X10", 8, 10},
            {cygraph_face::alps, "Alpsfont", 8, 14},
            {cygraph_face::cyrillic, "Cyrillicfont", 8, 14},
            {cygraph_face::alps6, "Alps6Font", 8, 6},
            {cygraph_face::scribble, "Scribblefont", 8, 16},
            {cygraph_face::script, "Scriptfont", 8, 14},
            {cygraph_face::script2, "Script2Font", 8, 14},
            {cygraph_face::dragon, "Dragonfont", 8, 16},
            {cygraph_face::font30, "Font30", 8, 13},
            {cygraph_face::side, "Sidefont", 8, 10},
            {cygraph_face::font3q, "Font3Q", 8, 12},
            {cygraph_face::similite, "Similitefont", 8, 14},
            {cygraph_face::italic, "Italicfont", 8, 14},
            {cygraph_face::font8x11sns, "Font8X11Sns", 8, 11},
            {cygraph_face::sanserif, "Sanseriffont", 8, 14},
            {cygraph_face::medieval, "Medievalfont", 8, 14},
            {cygraph_face::font8x8thin, "Font8X8Thin", 6, 8},
            {cygraph_face::hollow, "Hollowfont", 8, 14},
            {cygraph_face::frankfrt, "Frankfrtfont", 8, 14},
            {cygraph_face::fresno, "Fresnofont", 8, 14},
            {cygraph_face::oldeng, "Oldengfont", 8, 14},
            {cygraph_face::broadway, "Broadwayfont", 8, 14},
            {cygraph_face::hebrew, "Hebrewfont", 8, 14},
            {cygraph_face::italics, "Italicsfont", 8, 14},
            {cygraph_face::itt, "Ittfont", 8, 14},
            {cygraph_face::super, "Superfont", 8, 8},
            {cygraph_face::greek, "Greekfont", 8, 14},
            {cygraph_face::roman, "Romanfont", 8, 14},
            {cygraph_face::thai, "Thaifont", 8, 14},
            {cygraph_face::thin, "Thinfont", 8, 14},
            {cygraph_face::huge, "Hugefont", 8, 16},
            {cygraph_face::hylas, "Hylasfont", 8, 14},
            {cygraph_face::ocr2, "Ocr2Font", 8, 14},
            {cygraph_face::small_font, "Smallfont", 6, 6},
            {cygraph_face::font8x14thi, "Font8X14Thi", 8, 14},
            {cygraph_face::smalcaps, "Smalcapsfont", 8, 14},
            {cygraph_face::stretch, "Stretchfont", 8, 14},
            {cygraph_face::senapl, "Senaplfont", 8, 14},
            {cygraph_face::deco, "Decofont", 8, 16},
            {cygraph_face::hearst, "Hearstfont", 8, 16},
        };
        return fonts;
    }

    TEST_CASE("every Cyest Graph font: its bytes, its 256 codes, each glyph drawn bit for bit from them") {
        REQUIRE(built_ins().size() == 61);
        for (const built_in& b : built_ins()) {
            const std::string name = b.name;
            CAPTURE(name);
            const bitmap_font& font = cygraph_font(b.face);
            const auto file = cygraph_font_file(b.face);
            REQUIRE(file.size() == static_cast<std::size_t>(2 + 256 * b.rows));
            CHECK(file[0] == b.width);
            CHECK(file[1] == b.rows);
            CHECK(font.get_name() == name);
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_first_char() == 0);
            CHECK(font.get_last_char() == 255);
            CHECK(font.get_metrics().pixel_height == b.rows);
            // One bit more than the width, of a row's 8
            const int drawn = std::min(b.width + 1, 8);
            for (int code = 0; code < 256; ++code) {
                CAPTURE(code);
                const bitmap_view glyph = font.get_glyph(static_cast<char32_t>(code));
                for (int y = 0; y < b.rows; ++y) {
                    const auto byte = file[static_cast<std::size_t>(2 + code * b.rows + y)];
                    for (int x = 0; x < 8; ++x) {
                        const bool bit = x < drawn && ((byte >> (7 - x)) & 1) != 0;
                        const bool ink = x < glyph.width() && y < glyph.height()
                                         && glyph.pixel(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y));
                        CHECK(ink == bit);
                    }
                }
                CHECK(advance(font, static_cast<char32_t>(code)) == b.width);
            }
        }
        CHECK_THROWS_AS((void)cygraph_font(static_cast<cygraph_face>(61)), std::runtime_error);
        CHECK_THROWS_AS((void)cygraph_font_file(static_cast<cygraph_face>(61)), std::runtime_error);
    }

    TEST_CASE("the fonts 6 pixels wide draw a 7th column and move by 6, as OutTextXY did") {
        const bitmap_font& six = cygraph_font(cygraph_face::small_font);
        CHECK(row(six, U'H', 1) == "..##..#");
        CHECK(advance(six, U'H') == 6);
        const bitmap_font& thin = cygraph_font(cygraph_face::font8x8thin);
        CHECK(row(thin, U'w', 2) == "#.....#");
        CHECK(advance(thin, U'w') == 6);
        // An 8-pixel font draws its 8 columns and moves by 8
        CHECK(cygraph_font(cygraph_face::dragon).get_glyph(U'A').width() == 8);
        CHECK(advance(cygraph_font(cygraph_face::dragon), U'A') == 8);
    }
}
