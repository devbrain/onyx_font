//
// Created by igor on 02/01/2027.
//
// Jou-Nan Chen's fonts: each one against its file, and the spacing his units drew with.
//

#include <doctest/doctest.h>

#include <onyx_font/chen_font.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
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

    /// Whether @p code draws anything
    bool has_ink(const bitmap_font& font, char32_t code) {
        const bitmap_view glyph = font.get_glyph(code);
        for (int y = 0; y < glyph.height(); ++y) {
            for (int x = 0; x < glyph.width(); ++x) {
                if (glyph.pixel(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y))) {
                    return true;
                }
            }
        }
        return false;
    }

    struct built_in {
        chen_face face;
        const char* name;
        int width;  // nominal
        int rows;
        bool proportional;
        int glyphs; // 96 from 32, 256 from 0, 36 digits and capitals, 45 from 97
    };

    const std::vector<built_in>& built_ins() {
        static const std::vector<built_in> fonts{
            {chen_face::small_6x6, "0606", 6, 6, false, 96},
            {chen_face::small_6x8, "0608", 6, 8, false, 96},
            {chen_face::art_8x8, "0808ART", 8, 8, false, 96},
            {chen_face::computer_8x8, "0808COM", 8, 8, false, 96},
            {chen_face::old_8x8, "0808OLD", 8, 8, false, 96},
            {chen_face::thin_8x8, "0808ONE#", 8, 8, true, 96},
            {chen_face::simple_8x8, "0808SIM#", 8, 8, true, 96},
            {chen_face::space_8x8, "0808SPC", 8, 8, false, 96},
            {chen_face::space2_8x8, "0808SPC2", 8, 8, false, 96},
            {chen_face::thin_8x12, "0812ONE", 8, 12, false, 96},
            {chen_face::thin_8x14, "0814ONE", 8, 14, false, 96},
            {chen_face::system_9x12, "0912SYS", 9, 12, false, 256},
            {chen_face::computer_9x16, "0916COM", 9, 16, false, 96},
            {chen_face::courier_9x16, "0916COUR", 9, 16, false, 96},
            {chen_face::old_9x16, "0916OLD", 9, 16, false, 96},
            {chen_face::roman_9x16, "0916ROM", 9, 16, false, 256},
            {chen_face::system_9x16, "0916SYS", 9, 16, false, 256},
            {chen_face::simple_12x12, "1212SIM#", 12, 12, true, 96},
            {chen_face::roman_12x16, "1216ROM#", 12, 16, true, 96},
            {chen_face::bold_16x16, "1616BLD#", 16, 16, true, 96},
            {chen_face::chinese_16x16, "1616CHN", 16, 16, false, 45},
            {chen_face::computer_16x16, "1616COM", 16, 16, false, 96},
            {chen_face::cut_16x16, "1616CUT", 16, 16, false, 96},
            {chen_face::gothic_16x16, "1616GTH#", 16, 16, true, 96},
            {chen_face::hand_16x16, "1616HND", 16, 16, false, 96},
            {chen_face::lcd_16x16, "1616LCD", 16, 16, false, 36},
            {chen_face::old_16x16, "1616OLD", 16, 16, false, 96},
            {chen_face::roman_16x16, "1616ROM#", 16, 16, true, 96},
            {chen_face::simple_16x16, "1616SIM#", 16, 16, true, 96},
            {chen_face::space_16x16, "1616SPC", 16, 16, false, 96},
            {chen_face::space2_16x16, "1616SPC2", 16, 16, false, 96},
            {chen_face::bold_24x24, "2424BLD", 24, 24, false, 36},
            {chen_face::roman_24x24, "2424ROM", 24, 24, false, 36},
            {chen_face::round_24x24, "2424ROUD", 24, 24, false, 36},
        };
        return fonts;
    }

    /// The code glyph i of the file shows
    char32_t code_of(const built_in& b, int i) {
        switch (b.glyphs) {
            case 96: return static_cast<char32_t>(32 + i);
            case 256: return static_cast<char32_t>(i);
            case 36: return static_cast<char32_t>(i < 10 ? U'0' + i : U'A' + (i - 10));
            default: return static_cast<char32_t>(97 + i);
        }
    }

    /// Bit (x, y) of glyph i in the file, rows of whole bytes, the 9-pixel fonts in 8 bits
    bool file_bit(std::span<const std::uint8_t> file, const built_in& b, int i, int x, int y) {
        const int row_bytes = b.width == 9 ? 1 : (b.width + 7) / 8;
        if (x >= row_bytes * 8) {
            return false;
        }
        const auto byte = file[static_cast<std::size_t>((i * b.rows + y) * row_bytes + x / 8)];
        return ((byte >> (7 - x % 8)) & 1) != 0;
    }

    TEST_CASE("every Chen font: its file, its codes, and its glyphs drawn bit for bit from the file") {
        for (const built_in& b : built_ins()) {
            const std::string name = b.name;
            CAPTURE(name);
            const bitmap_font& font = chen_font(b.face);
            const auto file = chen_font_file(b.face);
            const int row_bytes = b.width == 9 ? 1 : (b.width + 7) / 8;
            REQUIRE(file.size() == static_cast<std::size_t>(b.glyphs * b.rows * row_bytes));
            CHECK(font.get_name() == b.name);
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_metrics().pixel_height == b.rows);
            for (int i = 0; i < b.glyphs; ++i) {
                const char32_t code = code_of(b, i);
                CAPTURE(static_cast<unsigned>(code));
                REQUIRE(font.has_glyph(code));
                const bitmap_view glyph = font.get_glyph(code);
                int right = -1;
                for (int y = 0; y < b.rows; ++y) {
                    for (int x = 0; x < b.width; ++x) {
                        const bool drawn = x < glyph.width() && y < glyph.height()
                                           && glyph.pixel(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y));
                        CHECK(drawn == file_bit(file, b, i, x, y));
                        if (file_bit(file, b, i, x, y)) {
                            right = std::max(right, x);
                        }
                    }
                }
                if (!b.proportional) {
                    CHECK(advance(font, code) == b.width);
                } else if (right >= 0) {
                    CHECK(advance(font, code) == right + 2);
                } else {
                    CHECK(advance(font, code) == row_bytes * 8 / 2);
                }
            }
            if (b.glyphs == 36 || b.glyphs == 45) {
                REQUIRE(font.has_glyph(U' '));
                CHECK(advance(font, U' ') == b.width);
                CHECK_FALSE(has_ink(font, U' '));
            }
        }
        CHECK_THROWS_AS((void)chen_font(static_cast<chen_face>(34)), std::runtime_error);
        CHECK_THROWS_AS((void)chen_font_file(static_cast<chen_face>(34)), std::runtime_error);
    }

    TEST_CASE("Chen's fonts space as his units drew them") {
        // A proportional font: the ink's rightmost column plus 2
        const bitmap_font& thin = chen_font(chen_face::thin_8x8);
        CHECK(row(thin, U'A', 4) == "#####");
        CHECK(advance(thin, U'A') == 6);
        CHECK(row(thin, U'g', 3) == "#..#");
        CHECK(advance(thin, U'g') == 5);
        // ... and a glyph without ink half its width rounded up to a byte: 8 for the 12-pixel fonts
        CHECK(advance(thin, U' ') == 4);
        CHECK(advance(chen_font(chen_face::simple_12x12), U' ') == 8);
        CHECK(advance(chen_font(chen_face::roman_12x16), U' ') == 8);
        // The 9-pixel fonts keep their 9th column empty: é in Code Page 437
        const bitmap_font& system = chen_font(chen_face::system_9x16);
        CHECK(row(system, 0x82, 1) == ".######.");
        CHECK(advance(system, 0x82) == 9);
        CHECK(row(system, 0xC4, 7) == "########");
        // The 6-pixel fonts are 6 wide
        CHECK(row(chen_font(chen_face::small_6x6), U'A', 3) == ".####.");
    }

    TEST_CASE("Chen's digits and capitals, and his Chinese characters, on their codes") {
        const bitmap_font& lcd = chen_font(chen_face::lcd_16x16);
        CHECK(row(lcd, U'0', 0) == "...###########..");
        CHECK(row(lcd, U'A', 0) == "..############..");
        CHECK_FALSE(lcd.has_glyph(U'a'));
        CHECK_FALSE(lcd.has_glyph(U'!'));
        const bitmap_font& round = chen_font(chen_face::round_24x24);
        CHECK(round.has_glyph(U'Z'));
        CHECK_FALSE(round.has_glyph(U'['));
        const bitmap_font& chinese = chen_font(chen_face::chinese_16x16);
        CHECK(chinese.get_first_char() == U' ');
        CHECK(chinese.has_glyph(U'a'));
        CHECK(chinese.has_glyph(141));
        CHECK_FALSE(chinese.has_glyph(142));
        CHECK_FALSE(chinese.has_glyph(U'`'));
    }
}
