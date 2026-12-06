//
// Created by igor on 21/12/2025.
//
// Unit tests for bitmap_font
//

#include <doctest/doctest.h>
#include <onyx_font/font_factory.hh>
#include <onyx_font/bitmap_font.hh>
#include <algorithm>
#include "test_data.hh"

using namespace onyx_font;
using namespace onyx_font::test;

TEST_SUITE("bitmap_font") {

    // Helper to load the first bitmap font from HELVA.FON
    bitmap_font load_helva_font() {
        auto data = test_data::load_fon_helva();
        return font_factory::load_bitmap(data, 0);
    }

    TEST_CASE("default constructor creates empty font") {
        bitmap_font font;

        CHECK(font.get_name().empty());
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 0);
    }

    TEST_CASE("loaded font has correct name and properties") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();

        // First font in HELVA.FON is "Helv" at 6px
        CHECK(font.get_name() == "Helv");
        CHECK(font.get_first_char() == 32);
        CHECK(font.get_last_char() == 255);
        CHECK(font.get_default_char() == 96);
        CHECK(font.get_break_char() == 0);
    }

    TEST_CASE("loaded font has correct metrics") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        const auto& metrics = font.get_metrics();

        // First font in HELVA.FON is 6px height
        CHECK(metrics.pixel_height == 6);
        CHECK(metrics.ascent == 5);
        CHECK(metrics.internal_leading == 0);
        CHECK(metrics.external_leading == 0);
        CHECK(metrics.avg_width == 7);
        CHECK(metrics.max_width == 14);
    }

    TEST_CASE("get_glyph returns valid bitmap for ASCII characters") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();

        // Test some common ASCII characters
        for (uint8_t ch : {'A', 'Z', 'a', 'z', '0', '9', ' ', '!'}) {
            if (ch >= font.get_first_char() && ch <= font.get_last_char()) {
                auto glyph = font.get_glyph(ch);

                CHECK(glyph.width() > 0);
                CHECK(glyph.height() > 0);
                CHECK(glyph.height() == font.get_metrics().pixel_height);
            }
        }
    }

    TEST_CASE("glyph bitmap has correct dimensions") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();

        // Verify specific glyph dimensions for 6px Helv font
        auto glyph_A = font.get_glyph('A');
        CHECK(glyph_A.width() == 7);
        CHECK(glyph_A.height() == 6);

        auto glyph_M = font.get_glyph('M');
        CHECK(glyph_M.width() == 10);
        CHECK(glyph_M.height() == 6);

        auto glyph_i = font.get_glyph('i');
        CHECK(glyph_i.width() == 2);
        CHECK(glyph_i.height() == 6);

        auto glyph_space = font.get_glyph(' ');
        CHECK(glyph_space.width() == 2);
        CHECK(glyph_space.height() == 6);
    }

    TEST_CASE("glyph bitmap pixel access works") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        auto glyph = font.get_glyph('A');

        // Should be able to access any pixel within bounds without crashing
        for (uint16_t y = 0; y < glyph.height(); ++y) {
            for (uint16_t x = 0; x < glyph.width(); ++x) {
                // Just verify we can call pixel() without exception
                [[maybe_unused]] bool pixel = glyph.pixel(x, y);
            }
        }
    }

    TEST_CASE("glyph 'A' has some set pixels") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        auto glyph = font.get_glyph('A');

        // 'A' should have some pixels set (it's not empty)
        bool has_set_pixels = false;
        for (uint16_t y = 0; y < glyph.height() && !has_set_pixels; ++y) {
            for (uint16_t x = 0; x < glyph.width() && !has_set_pixels; ++x) {
                if (glyph.pixel(x, y)) {
                    has_set_pixels = true;
                }
            }
        }
        CHECK(has_set_pixels);
    }

    TEST_CASE("space glyph has no set pixels") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();

        // Space character (32) should typically have no set pixels
        if (' ' >= font.get_first_char() && ' ' <= font.get_last_char()) {
            auto glyph = font.get_glyph(' ');

            bool has_set_pixels = false;
            for (uint16_t y = 0; y < glyph.height() && !has_set_pixels; ++y) {
                for (uint16_t x = 0; x < glyph.width() && !has_set_pixels; ++x) {
                    if (glyph.pixel(x, y)) {
                        has_set_pixels = true;
                    }
                }
            }
            CHECK_FALSE(has_set_pixels);
        }
    }

    TEST_CASE("glyph row access works") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        auto glyph = font.get_glyph('W');

        for (uint16_t y = 0; y < glyph.height(); ++y) {
            auto row = glyph.row(y);
            CHECK(row.size() == glyph.stride_bytes());
        }
    }

    TEST_CASE("get_spacing returns valid spacing info") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        const auto& spacing = font.get_spacing('M');

        // B-space (black width) should match glyph width if set
        if (spacing.b_space.has_value()) {
            CHECK(*spacing.b_space > 0);
        }
    }

    TEST_CASE("multiple font sizes in FON file") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto data = test_data::load_fon_helva();
        auto fonts = font_factory::load_all_bitmaps(data);

        // HELVA.FON contains 3 sizes: 6px, 8px, 10px
        REQUIRE(fonts.size() == 3);

        // All fonts are named "Helv"
        for (const auto& font : fonts) {
            CHECK(font.get_name() == "Helv");
            CHECK(font.get_first_char() == 32);
            CHECK(font.get_last_char() == 255);
        }

        // Verify specific heights
        CHECK(fonts[0].get_metrics().pixel_height == 6);
        CHECK(fonts[1].get_metrics().pixel_height == 8);
        CHECK(fonts[2].get_metrics().pixel_height == 10);

        // Verify ascent values
        CHECK(fonts[0].get_metrics().ascent == 5);
        CHECK(fonts[1].get_metrics().ascent == 7);
        CHECK(fonts[2].get_metrics().ascent == 9);
    }

    TEST_CASE("out of range pixel access throws") {
        REQUIRE(test_data::file_exists(test_data::fon_helva()));

        auto font = load_helva_font();
        auto glyph = font.get_glyph('A');

        // Access beyond width should throw
        CHECK_THROWS((void)glyph.pixel(glyph.width(), 0));

        // Access beyond height should throw
        CHECK_THROWS((void)glyph.pixel(0, glyph.height()));
    }
}

// --------------------------------------------------------------------------------
// Code maps and multi-bit glyphs
// --------------------------------------------------------------------------------

namespace {
    // n glyphs of 1x1, glyph i drawn with value (i % (2^depth - 1)) + 1, so none is transparent
    bitmap_storage numbered_glyphs(std::size_t n, std::uint8_t depth = 1) {
        bitmap_builder builder(bit_order::msb_first, depth);
        const auto top = static_cast <unsigned>((1u << depth) - 1u);
        for (std::size_t i = 0; i < n; ++i) {
            auto w = builder.reserve_glyph(1, 1);
            w.set_value(0, 0, static_cast <std::uint8_t>(i % top + 1u));
        }
        return std::move(builder).build();
    }

    std::vector <glyph_spacing> widths(std::initializer_list <std::uint16_t> b) {
        std::vector <glyph_spacing> out;
        for (const auto w : b) {
            out.push_back({std::nullopt, w, std::nullopt});
        }
        return out;
    }
}

TEST_SUITE("bitmap_font code map") {
    TEST_CASE("a dense font finds codes first..last, glyph i at first + i") {
        const bitmap_font font("dense", 'A', 'C', 'B', ' ', {}, widths({1, 2, 3}), numbered_glyphs(3));
        CHECK(font.glyph_count() == 3);
        CHECK(font.find_glyph('A') == 0u);
        CHECK(font.find_glyph('C') == 2u);
        CHECK_FALSE(font.find_glyph('@').has_value());
        CHECK_FALSE(font.find_glyph('D').has_value());
        CHECK(font.has_glyph('B'));
        CHECK_FALSE(font.has_glyph(U'\u0141'));
        CHECK(font.get_spacing('B').b_space == 2);
        CHECK(font.get_spacing_at(2).b_space == 3);
        CHECK(font.get_codes() == std::vector <code_glyph>{{'A', 0}, {'B', 1}, {'C', 2}});
        CHECK_THROWS_AS((void)font.get_glyph('D'), std::out_of_range);
        CHECK_THROWS_AS((void)font.get_glyph_at(3), std::out_of_range);
        CHECK_THROWS_AS((void)font.get_spacing_at(3), std::out_of_range);
    }

    TEST_CASE("the dense constructor checks its sizes") {
        CHECK_THROWS(bitmap_font("short spacing", 'A', 'C', 'A', ' ', {}, widths({1, 2}), numbered_glyphs(3)));
        CHECK_THROWS(bitmap_font("short storage", 'A', 'C', 'A', ' ', {}, widths({1, 2, 3}), numbered_glyphs(2)));
        CHECK_THROWS(bitmap_font("backwards", 'C', 'A', 'A', ' ', {}, widths({1, 2, 3}), numbered_glyphs(3)));
    }

    TEST_CASE("codes above a byte need charset::unicode") {
        CHECK_THROWS(bitmap_font("wide", 0x100, 0x101, 0x100, ' ', {}, widths({1, 1}), numbered_glyphs(2)));
        CHECK_THROWS(bitmap_font("wide default", 'A', 'B', 0x2022, ' ', {}, widths({1, 1}), numbered_glyphs(2)));
        CHECK_THROWS(bitmap_font("wide map", {{0x2022, 0}}, '?', ' ', {}, widths({1}), numbered_glyphs(1),
                                 charset::latin1));
        const bitmap_font wide("wide", 0x100, 0x101, 0x100, ' ', {}, widths({1, 1}), numbered_glyphs(2),
                               charset::unicode);
        CHECK(wide.find_glyph(0x101) == 1u);
    }

    TEST_CASE("a code map: codes in any order, sharing glyphs, gaps between them") {
        // Three glyphs; U+4E00 and U+4E01 show the same one
        const bitmap_font font("map", {{0x4E01, 2}, {'a', 0}, {0x4E00, 2}, {'b', 1}}, 'a', ' ', {},
                               widths({1, 2, 3}), numbered_glyphs(3));
        CHECK(font.get_charset() == charset::unicode);
        CHECK(font.glyph_count() == 3);
        CHECK(font.get_first_char() == 'a');
        CHECK(font.get_last_char() == 0x4E01);
        CHECK(font.find_glyph('a') == 0u);
        CHECK(font.find_glyph('b') == 1u);
        CHECK(font.find_glyph(0x4E00) == 2u);
        CHECK(font.find_glyph(0x4E01) == 2u);
        CHECK_FALSE(font.find_glyph('c').has_value());
        CHECK_FALSE(font.find_glyph(0x4DFF).has_value());
        CHECK_FALSE(font.find_glyph(0x4E02).has_value());
        CHECK(font.get_spacing(0x4E00).b_space == 3);
        CHECK(font.get_glyph(0x4E01).value(0, 0) == font.get_glyph_at(2).value(0, 0));
        CHECK(font.get_codes() == std::vector <code_glyph>{{'a', 0}, {'b', 1}, {0x4E00, 2}, {0x4E01, 2}});
        CHECK_THROWS_AS((void)font.get_glyph('c'), std::out_of_range);
    }

    TEST_CASE("the code map constructor checks its entries") {
        CHECK_THROWS(bitmap_font("empty", {}, '?', ' ', {}, widths({1}), numbered_glyphs(1)));
        CHECK_THROWS(bitmap_font("twice", {{'a', 0}, {'a', 0}}, 'a', ' ', {}, widths({1}), numbered_glyphs(1)));
        CHECK_THROWS(bitmap_font("past the end", {{'a', 1}}, 'a', ' ', {}, widths({1}), numbered_glyphs(1)));
        CHECK_THROWS(bitmap_font("short spacing", {{'a', 0}}, 'a', ' ', {}, widths({}), numbered_glyphs(1)));
    }

    TEST_CASE("the font tells its glyphs' depth and transparent value") {
        CHECK(bitmap_font("one", 'A', 'A', 'A', ' ', {}, widths({1}), numbered_glyphs(1)).get_bits_per_pixel() == 1);
        bitmap_builder builder(bit_order::msb_first, 8, 0xFE);
        (void)builder.reserve_glyph(1, 1);
        const bitmap_font font("eight", 'A', 'A', 'A', ' ', {}, widths({1}), std::move(builder).build());
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0xFE);
        CHECK(font.get_glyph('A').value(0, 0) == 0xFE);
    }
}
