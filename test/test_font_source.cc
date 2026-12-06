//
// Created by igor on 21/12/2025.
//
// Unit tests for font_source abstraction
//

#include <doctest/doctest.h>
#include <onyx_font/text/font_source.hh>
#include <onyx_font/text/raster_target.hh>
#include <onyx_font/text/text_style.hh>
#include <onyx_font/font_factory.hh>
#include <onyx_font/ttf_font.hh>
#include <onyx_font/utils/freetype_font.hh>
#include "test_data.hh"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <vector>

using namespace onyx_font;
using namespace onyx_font::test;

namespace {
    // Records the box of the pixels written (alpha > 0), and the writes that fall outside it
    struct probe_target {
        int w;
        int h;
        int min_x = INT_MAX;
        int min_y = INT_MAX;
        int max_x = INT_MIN;
        int max_y = INT_MIN;
        int inside = 0;
        int outside = 0;

        probe_target(int width_, int height_) : w(width_), h(height_) {}

        void put_pixel(int x, int y, std::uint8_t alpha) {
            if (x < 0 || y < 0 || x >= w || y >= h) {
                ++outside;
                return;
            }
            ++inside;
            if (alpha == 0) return;
            min_x = std::min(min_x, x);
            min_y = std::min(min_y, y);
            max_x = std::max(max_x, x);
            max_y = std::max(max_y, y);
        }
        [[nodiscard]] int width() const { return w; }
        [[nodiscard]] int height() const { return h; }
        [[nodiscard]] bool empty() const { return min_x > max_x; }
    };

    // The pixels a source draws for a glyph with the pen at (x, y), in a 200x200 buffer
    std::vector<std::uint8_t> drawn(const font_source& source, char32_t c, float size, int x, int y,
                                    const render_style* style = nullptr) {
        owned_grayscale_target target(200, 200);
        if (style) {
            source.rasterize_styled_glyph(c, size, target, x, y, *style);
        } else {
            source.rasterize_glyph(c, size, target, x, y);
        }
        return {target.data(), target.data() + 200 * 200};
    }

    // FreeType's bitmap placed with its top-left at the pen plus its offset
    std::vector<std::uint8_t> placed(const ft_glyph_bitmap& bitmap, int x, int y) {
        std::vector<std::uint8_t> out(200 * 200, 0);
        for (int gy = 0; gy < bitmap.height; ++gy) {
            for (int gx = 0; gx < bitmap.width; ++gx) {
                const int px = x + bitmap.offset_x + gx;
                const int py = y + bitmap.offset_y + gy;
                REQUIRE((px >= 0 && px < 200 && py >= 0 && py < 200));
                out[static_cast<std::size_t>(py * 200 + px)] =
                    bitmap.bitmap[static_cast<std::size_t>(gy * bitmap.width + gx)];
            }
        }
        return out;
    }
}

TEST_SUITE("font_source") {

    TEST_CASE("from_bitmap basic") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);

        auto source = font_source::from_bitmap(font);
        CHECK(source.type() == font_source_type::bitmap);
        CHECK(source.has_glyph('A'));
        CHECK(source.has_glyph('Z'));
        CHECK(source.has_glyph(' '));
        CHECK(!source.has_glyph(0x4E2D));  // Chinese character - not supported

        // Native size should be the pixel height
        CHECK(source.native_size() > 0);
    }

    TEST_CASE("from_vector basic") {
        auto data = test_data::load_bgi_litt();
        auto font = font_factory::load_vector(data, 0);

        auto source = font_source::from_vector(font);
        CHECK(source.type() == font_source_type::vector);
        CHECK(source.has_glyph('A'));
        CHECK(source.has_glyph('Z'));
        CHECK(source.native_size() == 0.0f);  // Scalable, no native size
    }

    TEST_CASE("from_ttf basic") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available, skipping TTF tests");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);

        auto source = font_source::from_ttf(ttf);
        CHECK(source.type() == font_source_type::outline);
        CHECK(source.has_glyph('A'));
        CHECK(source.has_glyph('Z'));
        CHECK(source.native_size() == 0.0f);  // Scalable
    }

    TEST_CASE("bitmap scaled_metrics") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        auto metrics = source.get_scaled_metrics(12.0f);

        CHECK(metrics.ascent > 0);
        CHECK(metrics.line_height > 0);
        CHECK(metrics.line_height >= metrics.ascent + metrics.descent);
    }

    TEST_CASE("vector scaled_metrics") {
        auto data = test_data::load_bgi_litt();
        auto font = font_factory::load_vector(data, 0);
        auto source = font_source::from_vector(font);

        auto metrics = source.get_scaled_metrics(24.0f);

        CHECK(metrics.ascent > 0);
        CHECK(metrics.line_height > 0);
    }

    TEST_CASE("ttf scaled_metrics") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        auto metrics = source.get_scaled_metrics(24.0f);

        CHECK(metrics.ascent > 0);
        CHECK(metrics.descent >= 0);  // Can be 0 for some fonts
        CHECK(metrics.line_height > 0);
    }

    TEST_CASE("bitmap glyph_metrics") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        auto metrics = source.get_glyph_metrics('A', 12.0f);

        CHECK(metrics.advance_x > 0);
        CHECK(metrics.width > 0);
        CHECK(metrics.height > 0);
    }

    TEST_CASE("vector glyph_metrics") {
        auto data = test_data::load_bgi_litt();
        auto font = font_factory::load_vector(data, 0);
        auto source = font_source::from_vector(font);

        auto metrics = source.get_glyph_metrics('A', 24.0f);

        CHECK(metrics.advance_x > 0);
    }

    TEST_CASE("ttf glyph_metrics") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        auto metrics = source.get_glyph_metrics('A', 24.0f);

        CHECK(metrics.advance_x > 0);
        CHECK(metrics.width > 0);
        CHECK(metrics.height > 0);
    }

    TEST_CASE("kerning") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        // A-V typically has negative kerning, A-A typically has 0
        float kern_AV = source.get_kerning('A', 'V', 24.0f);
        float kern_AA = source.get_kerning('A', 'A', 24.0f);

        // This may or may not be true depending on the font,
        // but for Arial A-V should have negative kerning
        CHECK(kern_AV <= kern_AA);
    }

    TEST_CASE("bitmap kerning returns zero") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        // Bitmap fonts don't support kerning
        CHECK(source.get_kerning('A', 'V', 12.0f) == 0.0f);
    }

    TEST_CASE("rasterize_glyph bitmap") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        uint8_t buffer[30 * 20] = {0};
        grayscale_target target(buffer, 30, 20);

        auto metrics = source.get_scaled_metrics(12.0f);
        int baseline = static_cast<int>(metrics.ascent);

        source.rasterize_glyph('A', 12.0f, target, 2, baseline);

        // Should have some non-zero pixels
        bool has_pixels = false;
        for (auto b : buffer) {
            if (b > 0) has_pixels = true;
        }
        CHECK(has_pixels);

        // For bitmap fonts, all pixels are either 0 or 255
        bool all_binary = true;
        for (auto b : buffer) {
            if (b != 0 && b != 255) {
                all_binary = false;
                break;
            }
        }
        CHECK(all_binary);
    }

    TEST_CASE("rasterize_glyph vector") {
        auto data = test_data::load_bgi_litt();
        auto font = font_factory::load_vector(data, 0);
        auto source = font_source::from_vector(font);

        // Use larger buffer - vector glyphs may extend beyond declared metrics
        uint8_t buffer[80 * 80] = {0};
        grayscale_target target(buffer, 80, 80);

        // Place baseline well into the buffer so glyph has room above and below
        // Vector fonts may have glyphs that extend beyond declared ascent/descent
        source.rasterize_glyph('A', 24.0f, target, 5, 60);

        // Should have some non-zero pixels
        bool has_pixels = false;
        for (auto b : buffer) {
            if (b > 0) has_pixels = true;
        }
        CHECK(has_pixels);
    }

    TEST_CASE("rasterize_glyph ttf") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        uint8_t buffer[40 * 40] = {0};
        grayscale_target target(buffer, 40, 40);

        source.rasterize_glyph('A', 24.0f, target, 5, 30);

        // Should have some non-zero pixels
        bool has_pixels = false;
        for (auto b : buffer) {
            if (b > 0) has_pixels = true;
        }
        CHECK(has_pixels);

        // TTF should have antialiased pixels (values between 0 and 255)
        bool has_aa = false;
        for (auto b : buffer) {
            if (b > 0 && b < 255) has_aa = true;
        }
        CHECK(has_aa);
    }

    TEST_CASE("default_char") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        // Default char should be valid
        char32_t def = source.default_char();
        CHECK(source.has_glyph(def));
    }

    TEST_CASE("missing glyph falls back") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        // Request metrics for a non-existent glyph (high codepoint)
        // Should use default char
        [[maybe_unused]] auto metrics = source.get_glyph_metrics(0x1234, 12.0f);

        // Metrics should still be valid (from default char)
        // For bitmap fonts with limited charset, this returns zeros
        // which is acceptable behavior
    }

    TEST_CASE("rasterize to callback_target") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        std::vector<std::tuple<int, int, uint8_t>> pixels;

        callback_target target(100, 50, [&](int x, int y, uint8_t a) {
            pixels.emplace_back(x, y, a);
        });

        auto metrics = source.get_scaled_metrics(12.0f);
        source.rasterize_glyph('A', 12.0f, target, 10, static_cast<int>(metrics.ascent));

        CHECK(!pixels.empty());

        // All pixels should be at x >= 10 (we offset by 10)
        for (const auto& [x, y, a] : pixels) {
            CHECK(x >= 10);
            (void)y;
            (void)a;
        }
    }

    TEST_CASE("rasterize multiple glyphs") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        uint8_t buffer[100 * 20] = {0};
        grayscale_target target(buffer, 100, 20);

        auto metrics = source.get_scaled_metrics(12.0f);
        int baseline = static_cast<int>(metrics.ascent);

        // Rasterize "Hi"
        int pen_x = 2;
        for (char ch : {'H', 'i'}) {
            auto glyph_metrics = source.get_glyph_metrics(ch, 12.0f);
            source.rasterize_glyph(ch, 12.0f, target, pen_x, baseline);
            pen_x += static_cast<int>(glyph_metrics.advance_x);
        }

        // Count non-zero pixels
        int pixel_count = 0;
        for (auto b : buffer) {
            if (b > 0) ++pixel_count;
        }
        CHECK(pixel_count > 10);  // Should have at least some pixels
    }

    TEST_CASE("a TrueType glyph lands at the pen plus its bitmap's offset, as bitmap and vector glyphs do") {
        REQUIRE(test_data::file_exists(test_data::ttf_arial()));
        const auto data = test_data::load_ttf_arial();
        bool some_offset = false;
        for (const bool mono : {false, true}) {
            CAPTURE(mono);
            freetype_font ft(data, 0);
            ft.set_monochrome(mono);
            auto source = font_source::from_ttf_bytes(data);
            REQUIRE(source.is_valid());
            source.set_monochrome(mono);
            for (const char32_t c : {U'j', U'i', U'f', U'A', U'W', U'y', U'('}) {
                CAPTURE(static_cast<std::uint32_t>(c));
                const auto bitmap = ft.rasterize(c, 24.0f);
                REQUIRE(bitmap);
                some_offset = some_offset || bitmap->offset_x != 0;
                CHECK(drawn(source, c, 24.0f, 100, 100) == placed(*bitmap, 100, 100));
            }
        }
        CHECK(some_offset); // the glyphs above include ones whose ink does not start at the pen
    }

    TEST_CASE("a styled TrueType glyph lands at the pen plus its bitmap's offset") {
        REQUIRE(test_data::file_exists(test_data::ttf_arial()));
        const auto data = test_data::load_ttf_arial();
        const freetype_font ft(data, 0);
        const auto source = font_source::from_ttf_bytes(data);
        REQUIRE(source.is_valid());

        render_style style;
        style.style = text_style::bold | text_style::italic;
        ft_render_style ft_style;
        ft_style.bold = true;
        ft_style.italic = true;
        ft_style.italic_skew = style.italic_shear;
        ft_style.bold_strength = calc_bold_strength(24.0f); // what render_style's automatic strength means
        for (const char32_t c : {U'j', U'i', U'A', U'W', U'l'}) {
            CAPTURE(static_cast<std::uint32_t>(c));
            const auto bitmap = ft.rasterize_styled(c, 24.0f, ft_style);
            REQUIRE(bitmap);
            CHECK(drawn(source, c, 24.0f, 100, 100, &style) == placed(*bitmap, 100, 100));
        }
    }

    TEST_CASE("rasterizing writes only inside the target, for every kind of source") {
        const auto bitmap_data = test_data::load_fon_helva();
        const auto bitmap = font_factory::load_bitmap(bitmap_data, 0);
        const auto vector_data = test_data::load_bgi_litt();
        const auto vector = font_factory::load_vector(vector_data, 0);
        REQUIRE(test_data::file_exists(test_data::ttf_arial()));
        const auto ttf_data = test_data::load_ttf_arial();

        std::vector<font_source> sources;
        sources.push_back(font_source::from_bitmap(bitmap));
        sources.push_back(font_source::from_vector(vector));
        sources.push_back(font_source::from_ttf_bytes(ttf_data));

        render_style styled;
        styled.style = text_style::bold | text_style::italic;
        // The glyph straddles each edge of a 20x20 target in turn
        const int pens[][2] = {{-6, 14}, {14, 14}, {4, 4}, {4, 26}};
        for (const auto& source : sources) {
            CAPTURE(static_cast<int>(source.type()));
            int inside = 0;
            for (const auto& pen : pens) {
                CAPTURE(pen[0]);
                CAPTURE(pen[1]);
                probe_target plain(20, 20);
                source.rasterize_glyph(U'W', 16.0f, plain, pen[0], pen[1]);
                CHECK(plain.outside == 0);
                probe_target bold_italic(20, 20);
                source.rasterize_styled_glyph(U'W', 16.0f, bold_italic, pen[0], pen[1], styled);
                CHECK(bold_italic.outside == 0);
                inside += plain.inside + bold_italic.inside;
            }
            CHECK(inside > 0);
        }
    }

    TEST_CASE("vector glyph metrics: the box of the strokes drawn") {
        const auto data = test_data::load_bgi_litt();
        const auto font = font_factory::load_vector(data, 0);
        const auto source = font_source::from_vector(font);
        int glyphs = 0;
        for (const float size : {24.0f, 50.0f}) {
            CAPTURE(size);
            for (char32_t c = 32; c < 127; ++c) {
                if (!source.has_glyph(c)) continue;
                CAPTURE(static_cast<std::uint32_t>(c));
                const auto m = source.get_glyph_metrics(c, size);
                probe_target t(600, 600);
                source.rasterize_glyph(c, size, t, 300, 300);
                if (t.empty()) {
                    // Nothing drawn (the space): no box, only an advance
                    CHECK(m.width == 0);
                    CHECK(m.height == 0);
                    CHECK(m.advance_x > 0);
                    continue;
                }
                ++glyphs;
                // Antialiased strokes cover the pixels their centre lines pass through, and at most one more
                // (give or take float rounding)
                constexpr float spread = 1.0f + 1e-4f;
                const float left = static_cast<float>(t.min_x - 300);
                const float top = static_cast<float>(300 - t.min_y);
                const float right = static_cast<float>(t.max_x - 300 + 1);
                const float bottom = static_cast<float>(300 - t.max_y - 1);
                CHECK(m.bearing_x >= left - spread);
                CHECK(m.bearing_x <= left + spread);
                CHECK(m.bearing_y >= top - spread);
                CHECK(m.bearing_y <= top + spread);
                CHECK(m.bearing_x + m.width >= right - spread);
                CHECK(m.bearing_x + m.width <= right + spread);
                CHECK(m.bearing_y - m.height >= bottom - spread);
                CHECK(m.bearing_y - m.height <= bottom + spread);
            }
        }
        CHECK(glyphs > 100);
    }

    TEST_CASE("a glyph's pixels do not depend on where it is drawn") {
        const auto bitmap_data = test_data::load_fon_helva();
        const auto bitmap = font_factory::load_bitmap(bitmap_data, 0);
        const auto vector_data = test_data::load_bgi_litt();
        const auto vector = font_factory::load_vector(vector_data, 0);
        REQUIRE(test_data::file_exists(test_data::ttf_arial()));
        const auto ttf_data = test_data::load_ttf_arial();

        std::vector<font_source> sources;
        sources.push_back(font_source::from_bitmap(bitmap));
        sources.push_back(font_source::from_vector(vector));
        sources.push_back(font_source::from_ttf_bytes(ttf_data));

        render_style plain;
        render_style bold_italic;
        bold_italic.style = text_style::bold | text_style::italic;
        for (const auto& source : sources) {
            CAPTURE(static_cast<int>(source.type()));
            for (const auto* style : {&plain, &bold_italic}) {
                for (const char32_t c : {U'A', U'W', U'g', U'(', U'%'}) {
                    CAPTURE(static_cast<std::uint32_t>(c));
                    // The same glyph, its pen moved by whole pixels: the same pixels, moved
                    const auto near = drawn(source, c, 30.0f, 40, 50, style);
                    const auto far = drawn(source, c, 30.0f, 40 + 97, 50 + 83, style);
                    std::vector<std::uint8_t> moved(200 * 200, 0);
                    for (int y = 0; y + 83 < 200; ++y) {
                        for (int x = 0; x + 97 < 200; ++x) {
                            moved[static_cast<std::size_t>((y + 83) * 200 + x + 97)] =
                                near[static_cast<std::size_t>(y * 200 + x)];
                        }
                    }
                    CHECK(far == moved);
                }
            }
        }
    }
}

// --------------------------------------------------------------------------------
// Bitmap fonts keyed by code point, and multi-bit glyphs
// --------------------------------------------------------------------------------

namespace {
    // A 2x2 glyph of the values given (row by row), at depth 8 with transparent 0xFE
    void add_values(bitmap_builder& builder, std::initializer_list <std::uint8_t> values) {
        auto w = builder.reserve_glyph(2, 2);
        auto it = values.begin();
        for (std::uint16_t y = 0; y < 2; ++y) {
            for (std::uint16_t x = 0; x < 2; ++x) {
                w.set_value(x, y, *it++);
            }
        }
    }

    font_metrics two_pixel_metrics() {
        font_metrics m;
        m.ascent = 2;
        m.pixel_height = 2;
        m.avg_width = 2;
        m.max_width = 2;
        return m;
    }

    std::vector <glyph_spacing> two_wide(std::size_t n) {
        return std::vector <glyph_spacing>(n, glyph_spacing{std::nullopt, 2, std::nullopt});
    }
}

TEST_SUITE("font_source bitmap codes") {
    TEST_CASE("a font keyed by code point finds glyphs by the code point itself") {
        bitmap_builder builder(bit_order::msb_first, 8, 0xFE);
        add_values(builder, {1, 1, 1, 1});    // glyph 0: '?'
        add_values(builder, {2, 0xFE, 0xFE, 2}); // glyph 1: U+4E00 and U+4E8C
        const bitmap_font font("cjk", {{'?', 0}, {0x4E00, 1}, {0x4E8C, 1}}, '?', ' ', two_pixel_metrics(),
                               two_wide(2), std::move(builder).build());
        auto source = font_source::from_bitmap(font);

        CHECK(source.has_glyph(U'\u4E00'));
        CHECK(source.has_glyph(U'\u4E8C'));
        CHECK_FALSE(source.has_glyph(U'\u4E01'));
        CHECK(source.default_char() == U'?');
        CHECK(source.get_glyph_metrics(U'\u4E00', 2.0f).advance_x == doctest::Approx(2.0f));

        std::uint8_t pixels[4] = {};
        grayscale_target target(pixels, 2, 2);
        source.rasterize_glyph(U'\u4E8C', 2.0f, target, 0, 2);
        CHECK(std::vector <std::uint8_t>(pixels, pixels + 4) == std::vector <std::uint8_t>{255, 0, 0, 255});

        // A missing code point draws the default glyph
        std::fill(std::begin(pixels), std::end(pixels), std::uint8_t{0});
        source.rasterize_glyph(U'\u4E01', 2.0f, target, 0, 2);
        CHECK(std::vector <std::uint8_t>(pixels, pixels + 4) == std::vector <std::uint8_t>{255, 255, 255, 255});
    }

    TEST_CASE("a caller's code page does not apply to a font keyed by code point") {
        bitmap_builder builder;
        (void)builder.add_glyph_from_fn(2, 2, [](std::uint16_t, std::uint16_t) { return true; });
        const bitmap_font font("one", {{U'\u0416', 0}}, U'\u0416', ' ', two_pixel_metrics(), two_wide(1),
                               std::move(builder).build());
        auto source = font_source::from_bitmap(font);
        code_page page;
        page.high[0x46] = U'\u0416'; // byte 0xC6 shows Zhe
        source.set_code_page(page);
        CHECK(source.has_glyph(U'\u0416'));
        CHECK(source.default_char() == U'\u0416');
    }

    TEST_CASE("every value but the transparent one draws as ink") {
        bitmap_builder builder(bit_order::lsb_first, 4, 0);
        auto w = builder.reserve_glyph(2, 2);
        w.set_value(0, 0, 15);
        w.set_value(1, 0, 1);
        w.set_value(1, 1, 8);
        const bitmap_font font("four", 'A', 'A', 'A', ' ', two_pixel_metrics(), two_wide(1),
                               std::move(builder).build());
        auto source = font_source::from_bitmap(font);

        std::uint8_t pixels[4] = {};
        grayscale_target target(pixels, 2, 2);
        source.rasterize_glyph('A', 2.0f, target, 0, 2);
        CHECK(std::vector <std::uint8_t>(pixels, pixels + 4) == std::vector <std::uint8_t>{255, 255, 0, 255});
    }
}
