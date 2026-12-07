//
// Created by igor on 07/12/2026.
//
// Game fonts as the games shipped them. Every glyph of these fonts matches a decoder written
// separately (Lands of Lore: from the format's header layout; Jazz Jackrabbit: the way OpenJazz
// reads the files; Dune 2000: the way Westwood Font Editor reads them; Betrayal at Krondor, Rise
// of the Dragon and Abrams Battle Tank: the way ScummVM's Dynamix engine reads them; Space Quest
// V: the way ScummVM's SCI engine reads them; Tiberian Sun: from the format's header layout; Red
// Alert 2: from the header layouts, "fonT" in the field order of YRpp's BitFont; Eye of the
// Beholder: the way ScummVM's Kyra engine reads them; Sherlock Holmes: the way ScummVM's Sherlock
// engine reads them; Empire, King Arthur's Knights of the Round Table, Centurion and Pete Rose
// Pennant Fever: the way Westwood Font Editor reads them, Centurion's as its own drawing code does
// too; Front Page Sports Football Pro: its v4 and v5 the way ScummVM's Dynamix engine reads them,
// its v6 the way the editor reads them and, for 1 bit, the way the game's drawing code does;
// Wargame Construction Set: the way the editor reads it, the BIOS's 8 x 8 font layout the game
// hands it to; Transylvania: the way the editor reads it, its 96 glyphs the way ScummVM's
// Comprehend engine and the game's own code read them; Kings of the Beach: the way the editor
// reads it, and the game's drawing code too; Nox: the way OpenNox's decoder reads them, the "tNoF"
// ones the way the editor does too), and the glyphs checked here were checked by eye.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>

#include "test_data.hh"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using namespace onyx_font;
using onyx_font::test::test_data;

namespace {
    std::vector<std::uint8_t> game_file(std::string_view game, std::string_view file) {
        return test_data::load_file(test_data::base_path() / "game" / game / file);
    }

    std::string_view detected(const std::vector<std::uint8_t>& data) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(data);
        return dec ? dec->name() : std::string_view{"none"};
    }

    bitmap_font load(const std::vector<std::uint8_t>& data) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(data);
        REQUIRE(dec != nullptr);
        return dec->load(data, 0);
    }

    // The glyph's cell from the top: the font's height, or the glyph's where it is taller. A pixel
    // is its palette index in hex, one digit in fonts of up to 4 bits and two in 8-bit fonts; dots
    // are transparent.
    void check_cell(const bitmap_font& font, char32_t code, std::initializer_list<std::string_view> rows) {
        constexpr std::string_view hex = "0123456789ABCDEF";
        const bool two_digits = font.get_bits_per_pixel() > 4;
        CAPTURE(static_cast<std::uint32_t>(code));
        REQUIRE(font.has_glyph(code));
        const auto glyph = font.get_glyph(code);
        const auto transparent = font.get_transparent();
        const auto cell = std::max(glyph.height(), font.get_metrics().pixel_height);
        REQUIRE(cell == rows.size());
        std::uint16_t y = 0;
        for (const auto expected : rows) {
            std::string row;
            for (std::uint16_t x = 0; x < glyph.width(); ++x) {
                const auto v = y < glyph.height() ? glyph.value(x, y) : transparent;
                if (v == transparent) {
                    row += two_digits ? ".." : ".";
                    continue;
                }
                const auto index = static_cast<std::size_t>(v);
                if (two_digits) {
                    row += hex[index >> 4];
                }
                row += hex[index & 0x0F];
            }
            CAPTURE(y);
            CHECK(row == expected);
            ++y;
        }
    }

    // One font in two files: the same codes and metrics, and every glyph the same size with the
    // same pixels
    void check_same_glyphs(const bitmap_font& a, const bitmap_font& b) {
        REQUIRE(a.get_first_char() == b.get_first_char());
        REQUIRE(a.get_last_char() == b.get_last_char());
        CHECK(a.get_metrics().pixel_height == b.get_metrics().pixel_height);
        CHECK(a.get_metrics().ascent == b.get_metrics().ascent);
        for (char32_t code = a.get_first_char(); code <= a.get_last_char(); ++code) {
            CAPTURE(static_cast<std::uint32_t>(code));
            const auto ga = a.get_glyph(code);
            const auto gb = b.get_glyph(code);
            REQUIRE(ga.width() == gb.width());
            REQUIRE(ga.height() == gb.height());
            int differing = 0;
            for (std::uint16_t y = 0; y < ga.height(); ++y) {
                for (std::uint16_t x = 0; x < ga.width(); ++x) {
                    differing += ga.value(x, y) != gb.value(x, y) ? 1 : 0;
                }
            }
            CHECK(differing == 0);
        }
    }
}

TEST_SUITE("game fonts: real files") {
    TEST_CASE("Lands of Lore NEW6P.FNT: WWFont v3 small capitals, outlined; the comma drops below the baseline") {
        const auto data = game_file("lands_of_lore", "NEW6P.FNT");
        CHECK(detected(data) == "ww_v3");

        const auto font = load(data);
        CHECK(font.get_name() == "WWFont v3");
        CHECK(font.get_bits_per_pixel() == 4);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 225);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'A', {
            ".333..",
            "33123.",
            "31212.",
            "31112.",
            "31212.",
            "31212.",
            "32222.",
            "......",
        });
        check_cell(font, U',', {
            ".....",
            ".....",
            ".....",
            ".....",
            ".333.",
            "3312.",
            "3122.",
            "322..",
        });
    }

    TEST_CASE("Lands of Lore FONT6P.FNT: WWFont v3 in one colour, 6 pixels high") {
        const auto data = game_file("lands_of_lore", "FONT6P.FNT");
        CHECK(detected(data) == "ww_v3");

        const auto font = load(data);
        CHECK(font.get_bits_per_pixel() == 4);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 225);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 5);

        check_cell(font, U'H', {
            "1...1.",
            "1...1.",
            "11111.",
            "1...1.",
            "1...1.",
            "......",
        });
        check_cell(font, U'1', {
            ".1..",
            "11..",
            ".1..",
            ".1..",
            "111.",
            "....",
        });
    }

    TEST_CASE("Lands of Lore INTRO.FNT: WWFont v3 serif, shaded; descenders below the baseline") {
        const auto data = game_file("lands_of_lore", "INTRO.FNT");
        CHECK(detected(data) == "ww_v3");

        const auto font = load(data);
        CHECK(font.get_bits_per_pixel() == 4);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 173);
        CHECK(font.get_metrics().pixel_height == 19);
        CHECK(font.get_metrics().ascent == 13);

        check_cell(font, U'g', {
            ".......",
            ".......",
            ".......",
            ".......",
            ".......",
            ".......",
            ".51151.",
            "516611.",
            "11..11.",
            "11..11.",
            "11..11.",
            "516.11.",
            ".51111.",
            "....15.",
            "...516.",
            "11116..",
            "615....",
            ".6.....",
            ".......",
        });
        check_cell(font, U'Q', {
            "...........",
            "...........",
            "...........",
            "..61116....",
            ".5156515...",
            "615...516..",
            "11.....11..",
            "11.....11..",
            "11.....11..",
            "11.....11..",
            "615.6.516..",
            ".5151515...",
            "..611116...",
            ".....51111.",
            ".......516.",
            "........6..",
            "...........",
            "...........",
            "...........",
        });
    }

    TEST_CASE("Jazz Jackrabbit FONT2.0FN: JazzFntC; the header's line height (10) is not the baseline (8)") {
        const auto data = game_file("jazz_jackrabbit", "FONT2.0FN");
        CHECK(detected(data) == "jazz_c");

        const auto font = load(data);
        CHECK(font.get_name() == "JazzFntC");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0);
        CHECK(font.glyph_count() == 117);
        CHECK(font.get_metrics().pixel_height == 11);
        CHECK(font.get_metrics().ascent == 8);
        CHECK(font.get_spacing(U' ').b_space == 4);

        check_cell(font, U'A', {
            "..............",
            "....1810101010",
            "..18101B....10",
            "..101B......10",
            "..10........10",
            "..101010101010",
            "..10........10",
            "..10........10",
            "..............",
            "..............",
            "..............",
        });
        check_cell(font, U'g', {
            "..........",
            "..........",
            "..........",
            "1A1010101A",
            "101C....10",
            "10......10",
            "1A10101010",
            "........10",
            "........10",
            "..1010101A",
            "..........",
        });
    }

    TEST_CASE("Jazz Jackrabbit FONTINY.0FN: JazzFntC; descenders run past the baseline (9) and the line height (10)") {
        const auto data = game_file("jazz_jackrabbit", "FONTINY.0FN");
        CHECK(detected(data) == "jazz_c");

        const auto font = load(data);
        CHECK(font.glyph_count() == 78);
        CHECK(font.get_last_char() == U'z');
        CHECK(font.get_metrics().pixel_height == 12);
        CHECK(font.get_metrics().ascent == 9);
        CHECK(font.get_spacing(U' ').b_space == 5);

        check_cell(font, U'j', {
            "....",
            "..10",
            "..16",
            "....",
            "..10",
            "..10",
            "..10",
            "..10",
            "..10",
            "..10",
            "1610",
            "1010",
        });
    }

    TEST_CASE("Jazz Jackrabbit FONTMN1.0FN: JazzFntC with capitals and digits only") {
        const auto data = game_file("jazz_jackrabbit", "FONTMN1.0FN");
        CHECK(detected(data) == "jazz_c");

        const auto font = load(data);
        CHECK(font.glyph_count() == 37);
        CHECK(font.has_glyph(U'Z'));
        CHECK(font.has_glyph(U'9'));
        CHECK_FALSE(font.has_glyph(U'a'));
        CHECK(font.get_metrics().pixel_height == 22);
        CHECK(font.get_metrics().ascent == 21);
        CHECK(font.get_spacing(U' ').b_space == 12);

        check_cell(font, U'I', {
            "................",
            "................",
            "..E1E1E1E1E1E1..",
            "E1E4E6E6E6E6E4E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E6E7E7E7E7E6E1",
            "E1E4E6E6E6E6E4E1",
            "..E1E1E1E1E1E1..",
            "................",
        });
    }

    TEST_CASE("Jazz Jackrabbit FONTMN2.0FN: JazzFntC; small capitals at A-Z, big ones at a-z") {
        const auto data = game_file("jazz_jackrabbit", "FONTMN2.0FN");
        CHECK(detected(data) == "jazz_c");

        const auto font = load(data);
        CHECK(font.glyph_count() == 77);
        CHECK(font.get_metrics().pixel_height == 19);
        CHECK(font.get_metrics().ascent == 10);
        CHECK(font.get_glyph(U'J').width() == 9);
        CHECK(font.get_glyph(U'J').height() == 10);
        CHECK(font.get_glyph(U'j').width() == 9);
        CHECK(font.get_glyph(U'j').height() == 18);
    }

    TEST_CASE("Jazz Jackrabbit FONTBIG.0FN: JazzFntC; a 66 x 32 picture in the '+' slot makes the cell 32 high") {
        const auto data = game_file("jazz_jackrabbit", "FONTBIG.0FN");
        CHECK(detected(data) == "jazz_c");

        const auto font = load(data);
        CHECK(font.glyph_count() == 117);
        CHECK(font.get_glyph(U'+').width() == 66);
        CHECK(font.get_glyph(U'+').height() == 32);
        CHECK(font.get_metrics().pixel_height == 32);
        CHECK(font.get_metrics().ascent == 10);
    }

    TEST_CASE("Jazz Jackrabbit FONTS.000: JazzFnt in Mode X planes; 0xFE is transparent, 0 is black") {
        const auto data = game_file("jazz_jackrabbit", "FONTS.000");
        CHECK(detected(data) == "jazz");

        const auto font = load(data);
        CHECK(font.get_name() == "JazzFnt");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0xFE);
        CHECK(font.glyph_count() == 38);
        CHECK(font.has_glyph(U'%'));
        CHECK(font.get_metrics().pixel_height == 21);
        CHECK(font.get_metrics().ascent == 19);
        CHECK(font.get_spacing(U' ').b_space == 13);

        check_cell(font, U'I', {
            "..0F0F0F0F0F0F..",
            "0F0602020202060F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0200000000020F",
            "0F0602020202060F",
            "..0F0F0F0F0F0F..",
            "................",
            "................",
        });
    }

    TEST_CASE("Dune 2000 FONT.FNT: IG D2K in one colour, codes from 0x21 round to 0x1F, one pixel apart") {
        const auto data = game_file("dune_2000", "FONT.FNT");
        CHECK(detected(data) == "d2k");

        const auto font = load(data);
        CHECK(font.get_name() == "IG D2K");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 255);
        CHECK(font.glyph_count() == 256);
        CHECK(font.get_metrics().pixel_height == 14);
        CHECK(font.get_metrics().ascent == 11);
        CHECK(font.get_spacing(U' ').b_space == 5);
        CHECK(font.get_spacing(U'A').c_space == 1);

        check_cell(font, U'g', {
            "..........",
            "..........",
            "..........",
            "..........",
            "..01010101",
            "01......01",
            "01......01",
            "01......01",
            "01......01",
            "01......01",
            "..01010101",
            "........01",
            "01......01",
            "..010101..",
        });
        check_cell(font, U',', {
            "....",
            "....",
            "....",
            "....",
            "....",
            "....",
            "....",
            "....",
            "....",
            "....",
            "..01",
            "..01",
            "01..",
            "....",
        });
    }

    TEST_CASE("Dune 2000 FONTCOL.FNT: IG D2K shaded row by row, no gap") {
        const auto data = game_file("dune_2000", "FONTCOL.FNT");
        CHECK(detected(data) == "d2k");

        const auto font = load(data);
        CHECK(font.glyph_count() == 256);
        CHECK(font.get_metrics().pixel_height == 17);
        CHECK(font.get_metrics().ascent == 12);
        CHECK(font.get_spacing(U' ').b_space == 5);
        CHECK_FALSE(font.get_spacing(U'A').c_space.has_value());

        check_cell(font, U'y', {
            "............",
            "............",
            "............",
            "............",
            "0501....0501",
            "0601....0601",
            "0701....0701",
            "0801....0801",
            "0901....0901",
            "0A01....0A01",
            "010B0B0B0B01",
            "..0101010C01",
            "........0D01",
            "..0E0E0E0101",
            "..01010101..",
            "............",
            "............",
        });
    }

    TEST_CASE("Betrayal at Krondor GAME.FNT: DYN v4, RLE-packed 1-bit glyphs of their own widths from 0x20; the header's baseline") {
        const auto data = game_file("betrayal_at_krondor", "GAME.FNT");
        CHECK(detected(data) == "dyn_v4");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v4");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7E);
        CHECK(font.glyph_count() == 95);
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_metrics().ascent == 8);
        CHECK(font.get_spacing(U' ').b_space == 4);

        check_cell(font, U'K', {
            ".....",
            "1..1.",
            "1.1..",
            "11...",
            "1....",
            "11...",
            "1.1..",
            "1..1.",
            ".....",
            ".....",
        });
        check_cell(font, U'g', {
            ".....",
            ".....",
            ".....",
            ".11..",
            "1..1.",
            "1..1.",
            "1..1.",
            ".111.",
            "...1.",
            "111..",
        });
    }

    TEST_CASE("Betrayal at Krondor PUZZLE.FNT: DYN v4 with 251 codes from 0") {
        const auto data = game_file("betrayal_at_krondor", "PUZZLE.FNT");
        CHECK(detected(data) == "dyn_v4");

        const auto font = load(data);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 250);
        CHECK(font.glyph_count() == 251);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'A', {
            "......",
            "......",
            ".111..",
            "1...1.",
            "11111.",
            "1...1.",
            "1...1.",
            "......",
        });
    }

    TEST_CASE("Betrayal at Krondor SPELL.FNT: DYN v5, 8-bit spell icons on the cell's bottom row") {
        const auto data = game_file("betrayal_at_krondor", "SPELL.FNT");
        CHECK(detected(data) == "dyn_v5");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v5");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 95);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 9);
        CHECK(font.get_metrics().ascent == 9);

        check_cell(font, U'$', {
            "....................",
            "........6C6C23......",
            "........6C6E23......",
            "....6C6C6E6E6C6C23..",
            "....6C6E6E6E6E6E23..",
            "....23236C6E0623....",
            "........6C6E23......",
            "........6C6E23......",
            "........060606......",
        });
    }

    TEST_CASE("Space Quest V 0.FON: DYN SQ5, 1-bit glyphs of their own sizes; code page 437 above 0x7F") {
        const auto data = game_file("space_quest_5", "0.FON");
        CHECK(detected(data) == "dyn_sq5");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN SQ5");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 255);
        CHECK(font.glyph_count() == 256);
        CHECK(font.get_metrics().pixel_height == 9);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_spacing(U' ').b_space == 5);

        check_cell(font, U'S', {
            "..1111.",
            ".11..11",
            ".11....",
            "..1111.",
            ".....11",
            ".11..11",
            "..1111.",
            ".......",
            ".......",
        });
        check_cell(font, U'y', {
            ".......",
            ".......",
            ".11..11",
            ".11..11",
            ".11..11",
            "..11111",
            ".....11",
            ".11111.",
            ".......",
        });
        check_cell(font, 0x82, { // code page 437's é
            ".....1.",
            "....1..",
            "..1111.",
            ".11..11",
            ".111111",
            ".11....",
            "..1111.",
            ".......",
            ".......",
        });
    }

    TEST_CASE("Space Quest V 2510.FON: copies of the filler dot in unused codes do not move the baseline off the letters") {
        const auto data = game_file("space_quest_5", "2510.FON");
        CHECK(detected(data) == "dyn_sq5");

        const auto font = load(data);
        CHECK(font.get_metrics().pixel_height == 15);
        CHECK(font.get_metrics().ascent == 12);

        check_cell(font, U'S', {
            ".........",
            ".........",
            "..1111...",
            ".11..11..",
            "11....11.",
            "111......",
            ".1111....",
            "..11111..",
            "....1111.",
            "11....11.",
            ".11..111.",
            "..11111..",
            ".........",
            ".........",
            ".........",
        });
        check_cell(font, 0xA9, { // an unused code: the filler
            "1.", "..", "..", "..", "..", "..", "..", "..", "..", "..", "..", "..", "..", "..", "..",
        });
    }

    TEST_CASE("Rise of the Dragon 8X8.FNT: DYN v3, 8 x 8 glyphs from 0x20, icons past 0x7F") {
        const auto data = game_file("rise_of_the_dragon", "8X8.FNT");
        CHECK(detected(data) == "dyn_v3");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v3");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x88);
        CHECK(font.glyph_count() == 105);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'g', {
            "........",
            "........",
            ".111.11.",
            "11..11..",
            "11..11..",
            ".11111..",
            "....11..",
            "11111...",
        });
        check_cell(font, 0x87, {
            "..111...",
            ".1...1..",
            "1.....1.",
            "1..1..1.",
            "1.....1.",
            ".1...1..",
            "..111...",
            "........",
        });
    }

    TEST_CASE("Rise of the Dragon 7X8.FNT: DYN v4, LZW-packed; rows of the 9-pixel glyphs take two bytes") {
        const auto data = game_file("rise_of_the_dragon", "7X8.FNT");
        CHECK(detected(data) == "dyn_v4");

        const auto font = load(data);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_spacing(U' ').b_space == 9);

        check_cell(font, U'M', {
            "1...1.",
            "11.11.",
            "1.1.1.",
            "1...1.",
            "1...1.",
            "1...1.",
            "1...1.",
            "......",
        });
        check_cell(font, U'g', {
            "......",
            "......",
            ".1111.",
            "1...1.",
            "1...1.",
            ".1111.",
            "....1.",
            "1111..",
        });
        check_cell(font, U'_', {
            ".........",
            ".........",
            ".........",
            ".........",
            ".........",
            ".........",
            ".........",
            "11111111.",
        });
    }

    TEST_CASE("Rise of the Dragon DRAGON.FNT: DYN v4, LZW-packed; the header's baseline (5) above the descenders") {
        const auto data = game_file("rise_of_the_dragon", "DRAGON.FNT");
        CHECK(detected(data) == "dyn_v4");

        const auto font = load(data);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x83);
        CHECK(font.glyph_count() == 100);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 5);

        check_cell(font, U'g', {
            ".....",
            ".111.",
            "1..1.",
            ".111.",
            "...1.",
            "111..",
            ".....",
            ".....",
        });
    }

    TEST_CASE("Tiberian Sun 6POINT.FNT: WWFont v4 whose header size is stale and whose glyphs an older font's bytes follow") {
        const auto data = game_file("tiberian_sun", "6POINT.FNT");
        // The header claims 9,798 bytes, like every Tiberian Sun font
        CHECK(data.size() == 15277);
        CHECK((data[0] | data[1] << 8) == 9798);
        CHECK(detected(data) == "ww_v4");

        const auto font = load(data);
        CHECK(font.get_name() == "WWFont v4");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 254);
        CHECK(font.glyph_count() == 255);
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_metrics().ascent == 10); // no descenders: the outline's bottom row

        check_cell(font, U'T', {
            "..............",
            "..0202020202..",
            "02010101010102",
            "..0202010202..",
            "....020102....",
            "....020102....",
            "....020102....",
            "....020102....",
            "....020102....",
            "......02......",
        });
        check_cell(font, U'g', {
            "................",
            "................",
            "....02020202....",
            "..020101010102..",
            "0201020202020102",
            "0201020202020102",
            "..02010101010102",
            "....020202020102",
            "..020101010102..",
            "....02020202....",
        });
    }

    TEST_CASE("Tiberian Sun KIA6PT.FNT: WWFont v4 whose header size is larger than the file") {
        const auto data = game_file("tiberian_sun", "KIA6PT.FNT");
        CHECK(data.size() == 7430);
        CHECK((data[0] | data[1] << 8) == 9798);
        CHECK(detected(data) == "ww_v4");

        const auto font = load(data);
        CHECK(font.glyph_count() == 255);
        CHECK(font.get_metrics().pixel_height == 9);
        CHECK(font.get_metrics().ascent == 9);

        check_cell(font, U'K', {
            "..........",
            "..........",
            "..........",
            "01......01",
            "01....01..",
            "010101....",
            "01....01..",
            "01......01",
            "01......01",
        });
    }

    TEST_CASE("Red Alert 2 GAME.FNT: WW BitFont (Unicode), 34,193 code points sharing 29,655 glyphs") {
        const auto data = game_file("red_alert_2", "GAME.FNT");
        CHECK(detected(data) == "ww_bitfont_unicode");

        const auto font = load(data);
        CHECK(font.get_name() == "WW BitFont (Unicode)");
        CHECK(font.get_charset() == charset::unicode);
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 31);
        CHECK(font.get_last_char() == 65510);
        CHECK(font.glyph_count() == 29655);
        CHECK(font.get_codes().size() == 34193);
        CHECK(font.get_metrics().pixel_height == 17);
        // The Latin letters' baseline, though the ideographs reach row 16
        CHECK(font.get_metrics().ascent == 13);

        check_cell(font, U'R', {
            "......",
            "......",
            "......",
            "......",
            "11111.",
            "11..11",
            "11..11",
            "11..11",
            "11111.",
            "11.111",
            "11..11",
            "11..11",
            "11..11",
            "......",
            "......",
            "......",
            "......",
        });
        check_cell(font, U'\u0416', { // Ж, Cyrillic Zhe
            "........",
            "........",
            "........",
            "11.1.11.",
            "11.1.11.",
            "11.1.11.",
            ".11111..",
            ".11111..",
            "11.1.11.",
            "11.1.11.",
            "11.1.11.",
            "11.1.11.",
            "........",
            "........",
            "........",
            "........",
            "........",
        });
        check_cell(font, U'\u4E2D', { // 中, CJK "middle"
            "..............",
            "......11......",
            "......1.......",
            "......1.......",
            "1.....1.....1.",
            "11111111111111",
            "1.....1.....1.",
            "1.....1.....1.",
            "1.....1.....1.",
            "1.....1.....1.",
            "1111111111111.",
            "1.....1.....1.",
            "......1.......",
            "......1.......",
            "......1.......",
            "......1.......",
            "..............",
        });
    }

    TEST_CASE("Red Alert 2 MAP.FNT: WW BitFont (RA2), 1-bit glyphs for 0x1F-0xFF, one pixel apart") {
        const auto data = game_file("red_alert_2", "MAP.FNT");
        CHECK(detected(data) == "ww_bitfont");

        const auto font = load(data);
        CHECK(font.get_name() == "WW BitFont (RA2)");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x1F);
        CHECK(font.get_last_char() == 0xFF);
        CHECK(font.glyph_count() == 225);
        CHECK(font.get_metrics().pixel_height == 14);
        CHECK(font.get_metrics().ascent == 11);
        CHECK(font.get_spacing(U'g').c_space == 1);

        check_cell(font, U'g', {
            ".......",
            ".......",
            ".......",
            ".......",
            ".111111",
            "11...11",
            "11...11",
            "11...11",
            "11...11",
            "11..111",
            ".111.11",
            ".....11",
            "1....11",
            ".11111.",
        });
    }

    TEST_CASE("Red Alert 2 ED438FAD.FNT (named by its MIX id): WW BitFont (RA2) from 0x20") {
        const auto data = game_file("red_alert_2", "ED438FAD.FNT");
        CHECK(detected(data) == "ww_bitfont");

        const auto font = load(data);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0xFF);
        CHECK(font.glyph_count() == 224);
        CHECK(font.get_metrics().pixel_height == 9);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'A', {
            "..11..",
            "..11..",
            ".1..1.",
            ".1..1.",
            ".1111.",
            "1....1",
            "1....1",
            "......",
            "......",
        });
    }

    TEST_CASE("Eye of the Beholder FONT6.FNT: WWFont v2, 128 glyphs of 6 x 6, capitals only") {
        const auto data = game_file("eye_of_the_beholder", "FONT6.FNT");
        CHECK(detected(data) == "ww_v2");

        const auto font = load(data);
        CHECK(font.get_name() == "WWFont v2");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 127);
        CHECK(font.glyph_count() == 128);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 5);

        check_cell(font, U'B', {
            "1111..",
            "1...1.",
            "1111..",
            "1...1.",
            "1111..",
            "......",
        });
        check_cell(font, U'g', { // a small capital
            ".111..",
            "1.....",
            "1..11.",
            "1...1.",
            ".111..",
            "......",
        });
    }

    TEST_CASE("Eye of the Beholder FONT8.FNT: WWFont v2, 128 glyphs of 8 x 8, descenders inside the cell") {
        const auto data = game_file("eye_of_the_beholder", "FONT8.FNT");
        CHECK(detected(data) == "ww_v2");

        const auto font = load(data);
        CHECK(font.glyph_count() == 128);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'B', {
            "111111..",
            ".11..11.",
            ".11..11.",
            ".11111..",
            ".11..11.",
            ".11..11.",
            "11111...",
            "........",
        });
        check_cell(font, U'g', {
            "........",
            "........",
            "..11111.",
            ".11..11.",
            "..11111.",
            ".....1..",
            "..111...",
            "........",
        });
        check_cell(font, U',', {
            "........",
            "........",
            "........",
            "........",
            "..11....",
            "..11....",
            ".11.....",
            "........",
        });
    }

    TEST_CASE("Sherlock Holmes FONT1.VGS: MythFont, 8-bit glyphs at their y offsets; the capitals dip below the baseline") {
        const auto data = game_file("sherlock_holmes", "FONT1.VGS");
        CHECK(detected(data) == "mythos");

        const auto font = load(data);
        CHECK(font.get_name() == "MythFont");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0xFF);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7E);
        CHECK(font.glyph_count() == 95);
        CHECK(font.get_metrics().pixel_height == 10);
        // The lowercase letters' and digits' row: every capital and g j y f ( ) , $ end one lower,
        // 42 glyphs to the 41 on the baseline
        CHECK(font.get_metrics().ascent == 8);
        // The game's spacing: a space advances 5, a character its width + 1
        CHECK(font.get_spacing(U' ').b_space == 4);
        CHECK(font.get_spacing(U' ').c_space == 1);
        CHECK(font.get_spacing(U'H').c_space == 1);

        check_cell(font, U'H', {
            "................",
            "..000000......00",
            "00..0000....0000",
            "....0000....0000",
            "....000000000000",
            "....0000....0000",
            "....0000....0000",
            "....0000....0000",
            "000000......00..",
            "................",
        });
        check_cell(font, U'a', {
            "............",
            "............",
            "............",
            "....000000..",
            "..00..0000..",
            "0000..0000..",
            "0000..000000",
            "..0000..00..",
            "............",
            "............",
        });
        check_cell(font, U'g', {
            "............",
            "............",
            "............",
            "..0000000000",
            "0000..0000..",
            "0000..0000..",
            "..00000000..",
            "0000..0000..",
            "..000000....",
            "............",
        });
    }

    TEST_CASE("Sherlock Holmes FONT2.VGS: MythFont, the smaller font") {
        const auto data = game_file("sherlock_holmes", "FONT2.VGS");
        CHECK(detected(data) == "mythos");

        const auto font = load(data);
        CHECK(font.glyph_count() == 95);
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_metrics().ascent == 8);

        check_cell(font, U'S', {
            "..........",
            "..000000..",
            "00......00",
            "00........",
            "..000000..",
            "........00",
            "........00",
            "00......00",
            "..000000..",
            "..........",
        });
        check_cell(font, U'p', {
            "..........",
            "..........",
            "..........",
            "..000000..",
            "0000....00",
            "..00....00",
            "..00....00",
            "..000000..",
            "..00......",
            "..00......",
        });
    }

    TEST_CASE("Empire GOTHIC1.ESI: ESI Font, XORed 1-bit glyphs; the header's byte 0x0A is no baseline") {
        const auto data = game_file("empire", "GOTHIC1.ESI");
        CHECK(detected(data) == "esi");
        CHECK(data[0x0A] == 10);

        const auto font = load(data);
        CHECK(font.get_name() == "ESI Font");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 19);
        // The digits' and lowercase letters' row, 28 of 30, not the 10 in byte 0x0A
        CHECK(font.get_metrics().ascent == 16);
        CHECK(font.get_spacing(U' ').b_space == 10);

        check_cell(font, U'E', {
            "........1.....",
            "....1..111....",
            "...1..11111111",
            "..1..1.1.1111.",
            ".11.11.1...1..",
            ".1..11.1..1...",
            "11..11.1.1111.",
            "11..11.111111.",
            "11..11.1......",
            "111.11.1......",
            "111.1..1......",
            ".111...1....1.",
            ".1111..1..11..",
            "..111111111...",
            "....11111.....",
            "..............",
            "..............",
            "..............",
            "..............",
        });
        check_cell(font, U'x', {
            "..........",
            "..........",
            "..........",
            "..........",
            "...1.....1",
            "..11....11",
            ".1111..111",
            "1..11..1.1",
            "...11.1...",
            "....11....",
            "....11....",
            "....111...",
            "1..1.11..1",
            "111..1111.",
            "11....11..",
            "1.....1...",
            "..........",
            "..........",
            "..........",
        });
    }

    TEST_CASE("Abrams Battle Tank 6X6.FNT: DYN v2, 6 x 6 glyphs from 0x20, one byte a row") {
        const auto data = game_file("abrams_battle_tank", "6X6.FNT");
        CHECK(detected(data) == "dyn_v2");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v2");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 5);

        check_cell(font, U'T', {
            "11111.",
            "..1...",
            "..1...",
            "..1...",
            "..1...",
            "......",
        });
        check_cell(font, U'g', {
            "......",
            "..11..",
            ".1..1.",
            "..111.",
            "....1.",
            ".111..",
        });
    }

    TEST_CASE("Abrams Battle Tank 8X6.FNT: DYN v2, 8 x 8 cells, letters 6 high and descenders below") {
        const auto data = game_file("abrams_battle_tank", "8X6.FNT");
        CHECK(detected(data) == "dyn_v2");

        const auto font = load(data);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 6);

        check_cell(font, U'k', {
            "........",
            "1.......",
            "1.....1.",
            "1.....1.",
            "111111..",
            "1.....1.",
            "........",
            "........",
        });
        check_cell(font, U'y', {
            "........",
            "........",
            "1.....1.",
            "1.....1.",
            "1.....1.",
            ".111111.",
            "......1.",
            "111111..",
        });
    }

    TEST_CASE("King Arthur's Knights of the Round Table KORT.FNT: KORTFont, each glyph rising from the cell's bottom") {
        const auto data = game_file("knights_of_the_round_table", "KORT.FNT");
        CHECK(detected(data) == "kort");

        const auto font = load(data);
        CHECK(font.get_name() == "KORTFont");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 11);
        CHECK(font.get_metrics().ascent == 9);
        CHECK(font.get_spacing(U' ').b_space == 3);

        // Wider than 8: two bytes a row
        check_cell(font, U'M', {
            "...........",
            "...........",
            "111.....11.",
            ".1.1...11..",
            ".1.1..1.1..",
            ".1..1.1.1..",
            ".1..11..1..",
            ".1...1..1..",
            "111....111.",
            "...........",
            "...........",
        });
        check_cell(font, U'g', {
            "......",
            "......",
            "......",
            "......",
            ".1111.",
            "1..1..",
            ".11...",
            "1.....",
            ".111..",
            "1...1.",
            ".111..",
        });
    }

    // Centurion keeps its two fonts, without a header, in its overlay OVL0.OVL; these are cut from
    // offsets 0x1509C and 0x154B4. The game's descriptors for them (after each font) give the
    // height, the line spacing, one pixel between characters and one byte a row.
    TEST_CASE("Centurion OVL0.OVL at 0x1509C: CentFont, 8 rows, each glyph its y offset down") {
        const auto data = game_file("centurion", "OVL0_1509C.FNT");
        CHECK(detected(data) == "cent");

        const auto font = load(data);
        CHECK(font.get_name() == "CentFont");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 10); // 8 rows; 'g' and its kind 3 down
        CHECK(font.get_metrics().ascent == 8);
        CHECK(font.get_spacing(U' ').b_space == 3);
        CHECK(font.get_spacing(U' ').c_space == 1);
        CHECK(font.get_spacing(U'R').c_space == 1);

        check_cell(font, U'R', {
            "....",
            "111.",
            "1..1",
            "1..1",
            "111.",
            "1..1",
            "1..1",
            "1..1",
            "....",
            "....",
        });
        check_cell(font, U'g', {
            "....",
            "....",
            "....",
            ".111",
            "1..1",
            "1..1",
            "1..1",
            ".111",
            "...1",
            "111.",
        });
    }

    TEST_CASE("Centurion OVL0.OVL at 0x154B4: CentFont, 6 rows") {
        const auto data = game_file("centurion", "OVL0_154B4.FNT");
        CHECK(detected(data) == "cent");

        const auto font = load(data);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 6);
        CHECK(font.get_spacing(U' ').b_space == 1);
        CHECK(font.get_spacing(U' ').c_space == 1);

        check_cell(font, U'R', {
            "....",
            "111.",
            "1..1",
            "111.",
            "1..1",
            "1..1",
            "....",
            "....",
        });
        check_cell(font, U'g', {
            "...",
            "...",
            ".11",
            "1.1",
            "1.1",
            ".11",
            "..1",
            "11.",
        });
    }

    // Pete Rose Pennant Fever ships each of its two fonts twice, for CGA (.F4, 2 bits a pixel) and
    // EGA and Tandy (.F16, 4 bits a pixel); both store 1-bit glyphs with only 0 and the highest
    // value. The game draws a character into a whole 8-pixel cell.
    TEST_CASE("Pete Rose Pennant Fever FONT0.F4: DYN v1a, 8 x 8 cells, 2 bits a pixel") {
        const auto data = game_file("pete_rose_pennant_fever", "FONT0.F4");
        CHECK(detected(data) == "dyn_v1a");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v1a");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_glyph(U'R').width() == 8);
        CHECK(font.get_spacing(U'R').c_space.value_or(0) == 0);

        check_cell(font, U'R', {
            "111111..",
            ".11..11.",
            ".11..11.",
            ".11111..",
            ".11.11..",
            ".11..11.",
            "111..11.",
            "........",
        });
        check_cell(font, U'g', {
            "........",
            "........",
            ".111.11.",
            "11..11..",
            "11..11..",
            ".11111..",
            "....11..",
            "11111...",
        });
    }

    TEST_CASE("Pete Rose Pennant Fever FONT0.F16: DYN v1b, the same font at 4 bits a pixel") {
        const auto data = game_file("pete_rose_pennant_fever", "FONT0.F16");
        // A DYN v1b file reads as DYN v1a too (twice as tall); detection tries v1b first
        CHECK(detected(data) == "dyn_v1b");

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v1b");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.glyph_count() == 96);
        check_same_glyphs(font, load(game_file("pete_rose_pennant_fever", "FONT0.F4")));
    }

    TEST_CASE("Pete Rose Pennant Fever FONT1.F4: DYN v1a, 6 rows, the letters 5 wide in 8") {
        const auto data = game_file("pete_rose_pennant_fever", "FONT1.F4");
        CHECK(detected(data) == "dyn_v1a");

        const auto font = load(data);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 5);
        CHECK(font.get_glyph(U'R').width() == 8);

        check_cell(font, U'R', {
            "1111....",
            "1...1...",
            "1111....",
            "1..1....",
            "1...1...",
            "........",
        });
        check_cell(font, U'y', {
            "........",
            ".1..1...",
            ".1..1...",
            "..111...",
            "....1...",
            ".111....",
        });
    }

    TEST_CASE("Pete Rose Pennant Fever FONT1.F16: DYN v1b, the same font at 4 bits a pixel") {
        const auto data = game_file("pete_rose_pennant_fever", "FONT1.F16");
        CHECK(detected(data) == "dyn_v1b");

        const auto font = load(data);
        CHECK(font.glyph_count() == 96);
        check_same_glyphs(font, load(game_file("pete_rose_pennant_fever", "FONT1.F4")));
    }

    // Front Page Sports Football Pro: CREDFONT.FON and MEDCHISL.FNT ship loose, TTM/FBMEDIUM.FNT
    // in the game's TTM folder; 46424B6D.FON and 46428112.FON are cut from FILE.DAT, whose
    // directory keeps a hash of each name (these two start "FB": fbmedium.fon and fbsmall.fon, which
    // the game loads, by their heights). The fonts store 7 where the editor read a baseline,
    // whatever their glyphs; the game draws its underline on that row.
    TEST_CASE("Front Page Sports Football Pro CREDFONT.FON: DYN v6, 8 bits, glyphs of their own widths") {
        const auto data = game_file("front_page_sports_football_pro", "CREDFONT.FON");
        CHECK(detected(data) == "dyn_v6");
        CHECK(data[0x14] == 3); // flags: glyphs of their own widths, a byte a pixel

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v6");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_spacing(U' ').b_space == 5);

        check_cell(font, U'D', {
            "............",
            "DDDDDDDD09..",
            "DD......DD..",
            "DD......DD..",
            "DD......DD..",
            "DD......DD..",
            "DDDDDDDD09..",
            "............",
            "............",
            "............",
        });
        check_cell(font, U'g', {
            "..........",
            "..........",
            "..........",
            "09DDDDDD..",
            "DD....DD..",
            "DD....DD..",
            "09DDDDDD..",
            "......DD..",
            "..DDDD09..",
            "..........",
        });
    }

    TEST_CASE("Front Page Sports Football Pro FILE.DAT 46428112.FON: DYN v6, 1 bit; the baseline the ink's") {
        const auto data = game_file("front_page_sports_football_pro", "46428112.FON");
        CHECK(detected(data) == "dyn_v6");
        CHECK(data[0x14] == 1); // flags: glyphs of their own widths, 1 bit
        CHECK(data[0x15] == 7);

        const auto font = load(data);
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 11);
        CHECK(font.get_metrics().ascent == 8); // the letters end on row 8, not 7

        check_cell(font, U'A', {
            "........",
            ".1111...",
            "11..11..",
            "11..11..",
            "111111..",
            "11..11..",
            "11..11..",
            "11..11..",
            "........",
            "........",
            "........",
        });
        check_cell(font, U'g', {
            "........",
            "........",
            "........",
            ".11111..",
            "11..11..",
            "11..11..",
            "11..11..",
            ".11111..",
            "....11..",
            "11111...",
            "........",
        });
    }

    TEST_CASE("Front Page Sports Football Pro FILE.DAT 46424B6D.FON: DYN v6, 1 bit, the glyphs of TTM/FBMEDIUM.FNT") {
        const auto data = game_file("front_page_sports_football_pro", "46424B6D.FON");
        CHECK(detected(data) == "dyn_v6");
        CHECK(data[0x14] == 1);

        const auto font = load(data);
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 251);
        CHECK(font.get_metrics().pixel_height == 15);
        CHECK(font.get_metrics().ascent == 12);

        const auto v4 = game_file("front_page_sports_football_pro", "TTM/FBMEDIUM.FNT");
        CHECK(detected(v4) == "dyn_v4");
        const auto v4_font = load(v4);
        CHECK(v4_font.get_name() == "DYN v4");
        check_same_glyphs(font, v4_font);
    }

    TEST_CASE("Front Page Sports Football Pro MEDCHISL.FNT: DYN v5, the baseline 10 where the header says 7") {
        const auto data = game_file("front_page_sports_football_pro", "MEDCHISL.FNT");
        CHECK(detected(data) == "dyn_v5");
        CHECK(data[0x0B] == 7);

        const auto font = load(data);
        CHECK(font.get_name() == "DYN v5");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.glyph_count() == 96);
        CHECK(font.get_metrics().pixel_height == 15);
        CHECK(font.get_metrics().ascent == 10);

        check_cell(font, U'o', {
            "................",
            "................",
            "..02020202......",
            "020203030202....",
            "0101....0101....",
            "0101....0101....",
            "0202....0202....",
            "0202....0202....",
            "030202020203....",
            "..03030303......",
            "................",
            "................",
            "................",
            "................",
            "................",
        });
    }

    // Wargame Construction Set reads FONT.FNT and points interrupt vector 43h, the BIOS's 8 x 8
    // graphics font, at it: the BIOS draws the game's text from it, 8 pixels a character
    TEST_CASE("Wargame Construction Set FONT.FNT: WWFont v1, loaded by name; 128 glyphs of 8 x 8 from code 0") {
        const auto data = game_file("wargame_construction_set", "FONT.FNT");
        CHECK(detected(data) == "none"); // 1,024 bytes and nothing else: detection skips WWFont v1

        const auto* decoder = font_registry::instance().find_bitmap_decoder("ww_v1");
        REQUIRE(decoder != nullptr);
        CHECK(decoder->sniff(data));
        const auto font = decoder->load(data, 0);
        CHECK(font.get_name() == "WWFont v1");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 128);
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_glyph(U'R').width() == 8);

        // Codes 1-7 draw window frames: 1 is the double line's top left corner
        check_cell(font, 0x01, {
            "11111111",
            "1.......",
            "1.111111",
            "1.1.....",
            "1.1.....",
            "1.1.....",
            "1.1.....",
            "1.1.....",
        });
        check_cell(font, U'R', {
            "111111..",
            ".11..11.",
            ".11..11.",
            ".11111..",
            ".11.11..",
            ".11..11.",
            "111..11.",
            "........",
        });
        check_cell(font, U'g', {
            "........",
            "........",
            ".111.11.",
            "11..11..",
            "11..11..",
            ".11111..",
            "....11..",
            "11111...",
        });
    }

    // Transylvania reads CHARSET.GDA's 1,024 bytes from offset 4 and draws codes 0x20 on from them;
    // after the 96 glyphs of 0x20-0x7F the file is padding: zeros, but for one byte at 0x80
    TEST_CASE("Transylvania CHARSET.GDA: TranFont, 96 glyphs of 8 x 8 from 0x20; the padding after them not read") {
        const auto data = game_file("transylvania", "CHARSET.GDA");
        CHECK(detected(data) == "tran");
        const auto font = load(data);
        CHECK(font.get_name() == "TranFont");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK_FALSE(font.has_glyph(0x80));
        CHECK(font.get_metrics().pixel_height == 8);
        CHECK(font.get_metrics().ascent == 7);

        check_cell(font, U'D', {
            "11111...",
            "111111..",
            "11..11..",
            "11..11..",
            "11..11..",
            "111111..",
            "11111...",
            "........",
        });
        check_cell(font, U'g', {
            "........",
            "........",
            ".1111...",
            "11..11..",
            "11..11..",
            ".11111..",
            "....11..",
            ".1111...",
        });
        // The last glyph is the block the game draws as its cursor
        check_cell(font, 0x7F, {
            "11111111",
            "11111111",
            "11111111",
            "11111111",
            "11111111",
            "11111111",
            "11111111",
            "11111111",
        });
    }

    // Kings of the Beach ships no font file: its font is 637 bytes of the EGA program VBEGA, at
    // 0x2BC83 of the load image once EXEPACK unpacks it (DS:0B53; the CGA program VBCGA holds the
    // same bytes). The game draws a string's bytes through it from code 0: 0 ends the string, 1
    // starts a line 6 rows down, and every other code advances x by its width
    TEST_CASE("Kings of the Beach VBEGA: KotBFont, 91 glyphs of 6 rows from code 0; only space to Z drawn") {
        const auto data = game_file("kings_of_the_beach", "VBEGA_2BC83.FNT");
        CHECK(detected(data) == "kotb");
        const auto font = load(data);
        CHECK(font.get_name() == "KotBFont");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 0x5A);
        CHECK(font.glyph_count() == 91);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 5);
        CHECK(font.get_glyph(0x01).width() == 0); // the line break
        CHECK(font.get_glyph(U' ').width() == 4);
        CHECK(font.get_glyph(U'I').width() == 4);

        check_cell(font, U'M', {
            "1...1.",
            "11.11.",
            "1.1.1.",
            "1...1.",
            "1...1.",
            "......",
        });
        check_cell(font, U'Q', {
            ".11..",
            "1..1.",
            "1..1.",
            "1..1.",
            ".11..",
            "...1.",
        });
        // A solid block, 5 of its 6 columns inside the glyph's width
        check_cell(font, U'@', {
            "11111",
            "11111",
            "11111",
            "11111",
            "11111",
            ".....",
        });
    }

    // Nox's fonts, the Western release's (its small.fnt holds default.fnt's bytes): "tNoF", one
    // range of codes from glyph 0, and number.fnt's short header
    TEST_CASE("Nox default.fnt: WW BitFont (NoX), one range of codes 0x20-0xFF, 9 rows, one pixel apart") {
        const auto data = game_file("nox", "default.fnt");
        CHECK(detected(data) == "ww_bitfont_nox");
        const auto font = load(data);
        CHECK(font.get_name() == "WW BitFont (NoX)");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_charset() == charset::latin1);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0xFF);
        CHECK(font.glyph_count() == 224);
        CHECK(font.get_metrics().pixel_height == 9);
        CHECK(font.get_metrics().ascent == 7);
        CHECK(font.get_spacing(U'A').c_space == 1);

        check_cell(font, U'A', {
            "..11..",
            "..11..",
            ".1..1.",
            ".1..1.",
            ".1111.",
            "1....1",
            "1....1",
            "......",
            "......",
        });
        check_cell(font, U'g', {
            "....",
            "....",
            ".111",
            "1..1",
            "1..1",
            "1..1",
            ".111",
            "...1",
            "111.",
        });
        check_cell(font, 0xE9, { // e acute
            "..1.",
            ".1..",
            ".11.",
            "1..1",
            "1111",
            "1...",
            ".11.",
            "....",
            "....",
        });
    }

    TEST_CASE("Nox large.fnt: WW BitFont (NoX), one range of codes 0x1F-0xFF, 15 rows") {
        const auto data = game_file("nox", "large.fnt");
        CHECK(detected(data) == "ww_bitfont_nox");
        const auto font = load(data);
        CHECK(font.get_first_char() == 0x1F);
        CHECK(font.get_last_char() == 0xFF);
        CHECK(font.glyph_count() == 225);
        CHECK(font.get_metrics().pixel_height == 15);
        CHECK(font.get_metrics().ascent == 12);

        check_cell(font, U'A', {
            "...........",
            ".....11....",
            "....111....",
            "....1111...",
            "...11.11...",
            "...11.11...",
            "...11..11..",
            "..1111111..",
            "..11111111.",
            ".11.....11.",
            ".11......11",
            "11.......11",
            "...........",
            "...........",
            "...........",
        });
        check_cell(font, U'g', {
            ".......",
            ".......",
            ".......",
            ".......",
            ".111...",
            "11..111",
            "11..11.",
            "11..11.",
            "11..11.",
            ".1111..",
            "111111.",
            "11...11",
            "11...11",
            "1111111",
            ".1111..",
        });
    }

    TEST_CASE("Nox number.fnt: WW BitFont (NoX, short header), the digits in 6 rows") {
        const auto data = game_file("nox", "number.fnt");
        CHECK(detected(data) == "ww_bitfont_nox_short");
        const auto font = load(data);
        CHECK(font.get_name() == "WW BitFont (NoX, short header)");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == U'0');
        CHECK(font.get_last_char() == U'9');
        CHECK(font.glyph_count() == 10);
        CHECK_FALSE(font.has_glyph(U' '));
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_metrics().ascent == 6);
        CHECK(font.get_spacing(U'0').c_space == 1);

        check_cell(font, U'0', {
            ".111.",
            "11.11",
            "11.11",
            "11.11",
            "11.11",
            ".111.",
        });
        check_cell(font, U'7', {
            "11111",
            "...11",
            "..11.",
            ".11..",
            ".11..",
            ".11..",
        });
    }
}
