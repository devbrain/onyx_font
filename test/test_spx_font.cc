//
// Created by igor on 02/01/2027.
//
// The SPX Library's and Pix2's fonts: their decoders, and each built-in font against its file and
// the spacing its library drew with.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>
#include <onyx_font/pix2_font.hh>
#include <onyx_font/spx_font.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

using namespace onyx_font;

namespace {
    /// How far the pen moves past @p code
    int advance(const bitmap_font& font, char32_t code) {
        const glyph_spacing& s = font.get_spacing(code);
        return s.a_space.value_or(0) + s.b_space.value_or(0) + s.c_space.value_or(0);
    }

    /// The value of pixel (x, y) of @p code, 0 outside the glyph
    int value(const bitmap_font& font, char32_t code, int x, int y) {
        const bitmap_view glyph = font.get_glyph(code);
        if (x >= glyph.width() || y >= glyph.height()) {
            return 0;
        }
        return glyph.value(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y));
    }

    std::uint32_t u32(std::span<const std::uint8_t> file, std::size_t at) {
        return static_cast<std::uint32_t>(file[at] | (file[at + 1] << 8) | (file[at + 2] << 16))
               | (static_cast<std::uint32_t>(file[at + 3]) << 24);
    }

    int u16(std::span<const std::uint8_t> file, std::size_t at) {
        return file[at] | (file[at + 1] << 8);
    }

    const bitmap_font_decoder& decoder(const char* name) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(name);
        REQUIRE(dec != nullptr);
        return *dec;
    }

    struct spx_built_in {
        spx_face face;
        const char* name;
        int rows;
    };

    TEST_CASE("every SPX font: each sprite from its file, the pen moving past its ink by 2") {
        const std::vector<spx_built_in> fonts{
            {spx_face::stop, "STOP", 5}, {spx_face::defsfn, "DEFSFN", 6}, {spx_face::mono8, "MONO8", 8},
            {spx_face::scifi, "SCIFI", 8}, {spx_face::west, "WEST", 7},   {spx_face::sysf, "SYSF", 6},
            {spx_face::tiny, "TINY", 4},
        };
        for (const auto& b : fonts) {
            const std::string name = b.name;
            CAPTURE(name);
            const bitmap_font& font = spx_font(b.face);
            const auto file = spx_font_file(b.face);
            CHECK(decoder("spx_sfn").sniff(file));
            CHECK(font.get_name() == name);
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_metrics().pixel_height == b.rows);
            int widest = 0;
            for (int code = 0; code < 256; ++code) {
                const std::uint32_t at = u32(file, static_cast<std::size_t>(code) * 4);
                if (at != 0) {
                    widest = std::max(widest, u16(file, at));
                }
            }
            for (int code = 0; code < 256; ++code) {
                CAPTURE(code);
                const auto c = static_cast<char32_t>(code);
                const std::uint32_t at = u32(file, static_cast<std::size_t>(code) * 4);
                if (at == 0) {
                    if (code == ' ') {
                        REQUIRE(font.has_glyph(c));
                        CHECK(advance(font, c) == (widest + 1) / 2);
                        CHECK(font.get_glyph(c).height() == 0);
                    } else {
                        CHECK_FALSE(font.has_glyph(c));
                    }
                    continue;
                }
                REQUIRE(font.has_glyph(c));
                const int w = u16(file, at);
                const int h = u16(file, at + 2);
                int right = -1;
                for (int y = 0; y < b.rows; ++y) {
                    for (int x = 0; x < w; ++x) {
                        const int expected = y < h ? file[at + 4 + static_cast<std::size_t>(y * w + x)] : 0;
                        CHECK(value(font, c, x, y) == expected);
                        if (expected != 0) {
                            right = std::max(right, x);
                        }
                    }
                }
                CHECK(advance(font, c) == (right >= 0 ? right + 2 : w + 1));
            }
        }
        CHECK_THROWS_AS((void)spx_font(static_cast<spx_face>(7)), std::runtime_error);
        CHECK_THROWS_AS((void)spx_font_file(static_cast<spx_face>(7)), std::runtime_error);
        CHECK(spx_font_file(spx_face::stop).size() == 2822);
        CHECK(spx_font_file(spx_face::west).size() == 8557);
    }

    TEST_CASE("the SPX fonts' spacing, as DOSBox showed SPX_SFN drawing it") {
        // STOP lacks a space: it moves by half its widest glyph, 5, rounded up
        const bitmap_font& stop = spx_font(spx_face::stop);
        CHECK(advance(stop, U' ') == 3);
        CHECK_FALSE(stop.has_glyph(U'!'));
        CHECK(advance(spx_font(spx_face::west), U' ') == 6);
        CHECK(advance(spx_font(spx_face::mono8), U' ') == 4);
        // SCIFI's colours are its own
        const bitmap_font& scifi = spx_font(spx_face::scifi);
        std::vector<int> colours;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                const int v = value(scifi, U'A', x, y);
                if (v != 0 && std::find(colours.begin(), colours.end(), v) == colours.end()) {
                    colours.push_back(v);
                }
            }
        }
        CHECK(colours.size() > 1);
    }

    TEST_CASE("the SPX and Pix2 decoders read only their files, and are left out of detection") {
        CHECK_FALSE(decoder("spx_sfn").auto_detect());
        CHECK_FALSE(decoder("pix2").auto_detect());
        CHECK(decoder("pix2").sniff(pix2_font_file(pix2_face::small_font)));
        CHECK_FALSE(decoder("spx_sfn").sniff(pix2_font_file(pix2_face::small_font)));
        CHECK_FALSE(decoder("pix2").sniff(spx_font_file(spx_face::west)));
        // A table pointing past the file's end
        std::vector<std::uint8_t> bad(spx_font_file(spx_face::tiny).begin(), spx_font_file(spx_face::tiny).end());
        bad[33 * 4 + 1] = 0xFF;
        CHECK_FALSE(decoder("spx_sfn").sniff(bad));
        CHECK_THROWS((void)decoder("spx_sfn").load(bad, 0));
        // A Pix2 font one byte short, or with a glyph wider than 8
        const std::vector<std::uint8_t> cut(pix2_font_file(pix2_face::small_font).begin(),
                                            pix2_font_file(pix2_face::small_font).end() - 1);
        CHECK_FALSE(decoder("pix2").sniff(cut));
        std::vector<std::uint8_t> wide(pix2_font_file(pix2_face::small_font).begin(),
                                       pix2_font_file(pix2_face::small_font).end());
        wide[127 * 64 + 2 + 64] = 9;
        CHECK_FALSE(decoder("pix2").sniff(wide));
        CHECK_THROWS((void)decoder("pix2").load(wide, 0));
    }

    TEST_CASE("Pix2's SMALL: each glyph from its record, the pen moving by its width plus 1") {
        const bitmap_font& font = pix2_font(pix2_face::small_font);
        const auto file = pix2_font_file(pix2_face::small_font);
        REQUIRE(file.size() == 8385);
        CHECK(font.get_name() == "SMALL");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_first_char() == 1);
        CHECK(font.get_last_char() == 127);
        CHECK(font.get_metrics().pixel_height == 8);
        for (int code = 1; code <= 127; ++code) {
            CAPTURE(code);
            const auto c = static_cast<char32_t>(code);
            const int w = file[127 * 64 + 2 + static_cast<std::size_t>(code - 1)];
            const int h = file[127 * 64 + 2 + 127 + static_cast<std::size_t>(code - 1)];
            for (int y = 0; y < 8; ++y) {
                for (int x = 0; x < 8; ++x) {
                    const auto at = static_cast<std::size_t>((code - 1) * 64 + y * 8 + x);
                    const bool drawn = x < w && y < h && file[at] != 0;
                    CHECK((value(font, c, x, y) != 0) == drawn);
                }
            }
            CHECK(advance(font, c) == w + 1);
        }
        CHECK(value(font, U'A', 1, 0) == 1);
        CHECK(value(font, U'A', 0, 0) == 0);
        CHECK(advance(font, U'A') == 4);
        CHECK_THROWS_AS((void)pix2_font(static_cast<pix2_face>(1)), std::runtime_error);
        CHECK_THROWS_AS((void)pix2_font_file(static_cast<pix2_face>(1)), std::runtime_error);
    }
}
