//
// Created by igor on 02/01/2027.
//
// GrafX's fonts: the "gscharset" decoders, and each built-in font against its file and the spacing
// GrafX's writexy drew with.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>
#include <onyx_font/grafx_font.hh>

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

    int u16(std::span<const std::uint8_t> file, std::size_t at) {
        return file[at] | (file[at + 1] << 8);
    }

    const bitmap_font_decoder& bitmap_decoder() {
        const auto* dec = font_registry::instance().find_bitmap_decoder("gscharset");
        REQUIRE(dec != nullptr);
        return *dec;
    }

    const vector_font_decoder& vector_decoder() {
        const auto* dec = font_registry::instance().find_vector_decoder("gscharset");
        REQUIRE(dec != nullptr);
        return *dec;
    }

    struct bitmap_built_in {
        grafx_face face;
        const char* name;
    };

    const std::vector<bitmap_built_in>& bitmap_built_ins() {
        static const std::vector<bitmap_built_in> fonts{
            {grafx_face::antique, "antique"},   {grafx_face::atrax, "Atrax Font"},  {grafx_face::bold, "Bold Font"},
            {grafx_face::broadway, "broadway"}, {grafx_face::computer, "computer"}, {grafx_face::courier, "courier"},
            {grafx_face::descent, "descent"},   {grafx_face::dragon, "dragon"},     {grafx_face::frankfrt, "frankfurt"},
            {grafx_face::future, "future"},     {grafx_face::hollow, "hollow"},     {grafx_face::italic, "italic"},
            {grafx_face::lcd, "lcd"},           {grafx_face::lite, "lite"},         {grafx_face::medieval, "medieval"},
            {grafx_face::new_font, "New Font"}, {grafx_face::ocr, "ocr"},           {grafx_face::roman, "roman"},
            {grafx_face::sans, "sans"},         {grafx_face::scribble, "scribble"}, {grafx_face::script, "script"},
            {grafx_face::stakka, "stakka"},
        };
        return fonts;
    }

    TEST_CASE("the gscharset decoders: a bitmap one for types 2 and 3, a vector one for type 1") {
        CHECK(bitmap_decoder().auto_detect());
        for (const auto& b : bitmap_built_ins()) {
            CHECK(bitmap_decoder().sniff(grafx_font_file(b.face)));
            CHECK_FALSE(vector_decoder().sniff(grafx_font_file(b.face)));
        }
        const auto hyena = grafx_font_file(grafx_face::hyena);
        const auto littn2 = grafx_font_file(grafx_face::littn2);
        CHECK(bitmap_decoder().sniff(hyena));
        CHECK_FALSE(vector_decoder().sniff(hyena));
        CHECK(vector_decoder().sniff(littn2));
        CHECK_FALSE(bitmap_decoder().sniff(littn2));
        CHECK(font_registry::instance().find_bitmap_decoder(grafx_font_file(grafx_face::dragon)) == &bitmap_decoder());
        CHECK(font_registry::instance().find_vector_decoder(littn2) == &vector_decoder());
        CHECK(vector_decoder().load(littn2, 0).get_name() == "Small Font");
        CHECK_THROWS_AS((void)vector_decoder().load(littn2, 1), std::out_of_range);

        // A header without its signature, or cut short
        std::vector<std::uint8_t> bad(grafx_font_file(grafx_face::dragon).begin(),
                                      grafx_font_file(grafx_face::dragon).end());
        bad[1] = 'X';
        CHECK_FALSE(bitmap_decoder().sniff(bad));
        CHECK_THROWS((void)bitmap_decoder().load(bad, 0));
        const std::vector<std::uint8_t> cut(grafx_font_file(grafx_face::dragon).begin(),
                                            grafx_font_file(grafx_face::dragon).begin() + 64 + 100);
        CHECK_FALSE(bitmap_decoder().sniff(cut));
        CHECK_THROWS((void)bitmap_decoder().load(cut, 0));
        const std::vector<std::uint8_t> short_vector(littn2.begin(), littn2.begin() + 200);
        CHECK_FALSE(vector_decoder().sniff(short_vector));
    }

    TEST_CASE("GrafX's 22 bitmap fonts: each glyph bit for bit from its file, the pen moving by 9") {
        REQUIRE(bitmap_built_ins().size() == 22);
        for (const auto& b : bitmap_built_ins()) {
            const std::string name = b.name;
            CAPTURE(name);
            const bitmap_font& font = grafx_font(b.face);
            const auto file = grafx_font_file(b.face);
            REQUIRE(file.size() == 64 + 256 * 16);
            CHECK(font.get_name() == name);
            CHECK(font.get_charset() == charset::cp437);
            CHECK(font.get_first_char() == 0);
            CHECK(font.get_last_char() == 255);
            CHECK(font.get_metrics().pixel_height == 16);
            for (int code = 0; code < 256; ++code) {
                CAPTURE(code);
                for (int y = 0; y < 16; ++y) {
                    const auto byte = file[static_cast<std::size_t>(64 + code * 16 + y)];
                    for (int x = 0; x < 8; ++x) {
                        CHECK(value(font, static_cast<char32_t>(code), x, y) == ((byte >> x) & 1));
                    }
                }
                CHECK(advance(font, static_cast<char32_t>(code)) == 9);
            }
        }
        // The leftmost pixel is bit 0: SANS's F has its stem on the left
        CHECK(value(grafx_font(grafx_face::sans), U'F', 2, 5) == 1);
        CHECK(value(grafx_font(grafx_face::sans), U'F', 7, 5) == 0);
    }

    TEST_CASE("HYENA: its grey sprites from the file, at their offsets, moving by their width less one and 2") {
        const bitmap_font& font = grafx_font(grafx_face::hyena);
        const auto file = grafx_font_file(grafx_face::hyena);
        CHECK(font.get_name() == "Hyena");
        CHECK(font.get_first_char() == 32);
        CHECK(font.get_last_char() == 253);
        CHECK(font.get_metrics().pixel_height == 32);
        const std::size_t table = 64 + (253 - 32 + 1) * 2;
        for (int code = 32; code <= 253; ++code) {
            CAPTURE(code);
            const auto entry = 64 + static_cast<std::size_t>(code - 32) * 2;
            const std::size_t at = table + static_cast<std::size_t>(u16(file, entry));
            const int x0 = file[at];
            const int y0 = file[at + 1];
            const int stored = u16(file, at + 2);
            const int rows = u16(file, at + 4);
            if (code == 32 || stored == 0) {
                CHECK(advance(font, static_cast<char32_t>(code)) == 5);
                CHECK(font.get_glyph(static_cast<char32_t>(code)).height() == 0);
                continue;
            }
            CHECK(advance(font, static_cast<char32_t>(code)) == stored + 2);
            const int width = stored + 1;
            for (int y = 0; y < 32; ++y) {
                for (int x = 0; x < x0 + width; ++x) {
                    const bool inside = x >= x0 && y >= y0 && y < y0 + rows;
                    const auto offset = static_cast<std::size_t>((y - y0) * width + x - x0);
                    const int expected = inside ? file[at + 6 + offset] : 0;
                    CHECK(value(font, static_cast<char32_t>(code), x, y) == expected);
                    CHECK((expected == 0 || (expected >= 32 && expected <= 63)));
                }
            }
        }
        // ß, °, ⁿ and ² lie past the bytes the header gives; they are drawn
        for (const int code : {225, 248, 252, 253}) {
            const bitmap_view glyph = font.get_glyph(static_cast<char32_t>(code));
            bool ink = false;
            for (int y = 0; y < glyph.height(); ++y) {
                for (int x = 0; x < glyph.width(); ++x) {
                    ink = ink || glyph.value(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y)) != 0;
                }
            }
            CHECK(ink);
        }
    }

    TEST_CASE("LITTN2: its points as strokes from the baseline, moving by their widest x and 6") {
        const vector_font& font = grafx_vector_font(grafx_face::littn2);
        const auto file = grafx_font_file(grafx_face::littn2);
        CHECK(font.get_name() == "Small Font");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_first_char() == 32);
        CHECK(font.get_last_char() == 255);
        CHECK(font.get_default_char() == '?');
        // T's lowest point is the baseline, 21 rows down; the lowest of all is 28
        CHECK(font.get_metrics().ascent == 21);
        CHECK(font.get_metrics().descent == -7);
        CHECK(font.get_metrics().pixel_height == 28);
        const vector_glyph* space = font.get_glyph(' ');
        REQUIRE(space != nullptr);
        CHECK(space->width == 17);
        CHECK(space->strokes.empty());

        std::size_t at = 64;
        for (int code = 33; code <= 255; ++code) {
            CAPTURE(code);
            const int count = file[at];
            const vector_glyph* glyph = font.get_glyph(static_cast<std::uint8_t>(code));
            REQUIRE(glyph != nullptr);
            REQUIRE(glyph->strokes.size() == static_cast<std::size_t>(count));
            int x = 0;
            int y = 0;
            int widest = 0;
            bool stop = true;
            for (int k = 0; k < count; ++k) {
                const std::size_t p = at + 1 + static_cast<std::size_t>(k) * 4;
                const auto& s = glyph->strokes[static_cast<std::size_t>(k)];
                CHECK(s.type == (stop ? stroke_type::MOVE_TO : stroke_type::LINE_TO));
                x += s.dx;
                y += s.dy;
                CHECK(x == file[p]);
                CHECK(y == file[p + 1] - 21);
                stop = file[p + 2] != 0;
                if (k > 0) {
                    widest = std::max(widest, static_cast<int>(file[p]));
                }
            }
            CHECK(glyph->width == widest + 6);
            at += 1 + static_cast<std::size_t>(count) * 4;
        }
        CHECK(at == file.size());
        // A: 12 wide, from the baseline to 18 rows above it; " draws nothing
        CHECK(font.get_glyph('A')->width == 18);
        CHECK(font.get_glyph('"')->strokes.empty());
        CHECK(font.get_glyph('"')->width == 6);
        // &, ▒, ▓ and Φ have more points than the 16 GrafX kept
        CHECK(font.get_glyph('&')->strokes.size() == 20);
        CHECK(font.get_glyph(177)->strokes.size() == 19);
        CHECK(font.get_glyph(178)->strokes.size() == 22);
        CHECK(font.get_glyph(232)->strokes.size() == 17);
    }

    TEST_CASE("the GrafX lookups: each font where it belongs") {
        CHECK_THROWS_AS((void)grafx_font(grafx_face::littn2), std::runtime_error);
        CHECK_THROWS_AS((void)grafx_vector_font(grafx_face::dragon), std::runtime_error);
        CHECK_THROWS_AS((void)grafx_font(static_cast<grafx_face>(24)), std::runtime_error);
        CHECK_THROWS_AS((void)grafx_font_file(static_cast<grafx_face>(24)), std::runtime_error);
        CHECK(grafx_font_file(grafx_face::dragon).size() == 4160);
        CHECK(grafx_font_file(grafx_face::littn2).size() == 7023);
    }
}
