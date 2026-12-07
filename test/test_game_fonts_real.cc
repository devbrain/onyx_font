//
// Created by igor on 07/12/2026.
//
// Game fonts as the games shipped them. Every glyph of these fonts matches a decoder written
// separately from the format's description, and the glyphs checked here were checked by eye.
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

    // The glyph's cell from the top: the font's height, or the glyph's where it is taller.
    // '.' is transparent, a hex digit the palette index.
    void check_cell(const bitmap_font& font, char32_t code, std::initializer_list<std::string_view> rows) {
        constexpr std::string_view hex = "0123456789ABCDEF";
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
                row += v == transparent ? '.' : hex[v & 0x0Fu];
            }
            CAPTURE(y);
            CHECK(row == expected);
            ++y;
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
}
