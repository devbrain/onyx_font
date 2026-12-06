//
// Created by igor on 21/12/2025.
//
// Unit tests for text_rasterizer
//

#include <doctest/doctest.h>
#include <onyx_font/text/text_rasterizer.hh>
#include <onyx_font/text/raster_target.hh>
#include <onyx_font/font_factory.hh>
#include "test_data.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace onyx_font;
using namespace onyx_font::test;

TEST_SUITE("text_rasterizer") {

    TEST_CASE("construction and size") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));
        CHECK(raster.size() == 12.0f);  // Default size

        raster.set_size(24.0f);
        CHECK(raster.size() == 24.0f);
    }

    TEST_CASE("get_metrics bitmap") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        // Capture the native size BEFORE moving the source into the
        // rasterizer — reading from a moved-from object is UB. The old
        // variant-based font_source happened to leave the moved-from
        // pointer intact; the PIMPL'd version doesn't.
        float const expected_native = source.native_size();

        text_rasterizer raster(std::move(source));

        // Setting different size shouldn't affect bitmap font metrics
        raster.set_size(24.0f);

        auto metrics = raster.get_metrics();
        CHECK(metrics.line_height > 0);
        CHECK(metrics.ascent > 0);
        // Bitmap fonts return native metrics
        CHECK(metrics.line_height == expected_native);
    }

    TEST_CASE("get_metrics ttf") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);

        auto metrics = raster.get_metrics();
        CHECK(metrics.line_height > 0);
        CHECK(metrics.ascent > 0);
    }

    TEST_CASE("measure_glyph") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto metrics_a = raster.measure_glyph('A');
        auto metrics_i = raster.measure_glyph('i');

        CHECK(metrics_a.advance_x > 0);
        CHECK(metrics_i.advance_x > 0);
        CHECK(metrics_a.advance_x >= metrics_i.advance_x);  // 'A' is wider
    }

    TEST_CASE("measure_text basic") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto hello = raster.measure_text("Hello");
        auto hello_world = raster.measure_text("Hello World");

        CHECK(hello.width > 0);
        CHECK(hello.height > 0);
        CHECK(hello_world.width > hello.width);
        CHECK(hello.height == hello_world.height);  // Same line height
    }

    TEST_CASE("measure_text empty") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto empty = raster.measure_text("");
        CHECK(empty.width == 0);
        CHECK(empty.height == 0);
    }

    TEST_CASE("measure_text UTF-8") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);

        // Measure text with accented characters
        auto cafe = raster.measure_text("café");
        CHECK(cafe.width > 0);
        CHECK(cafe.height > 0);
    }

    TEST_CASE("line_height") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        float lh = raster.line_height();
        CHECK(lh > 0);
        CHECK(lh == raster.get_metrics().line_height);
    }

    TEST_CASE("rasterize_glyph") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        uint8_t buffer[30 * 20] = {0};
        grayscale_target target(buffer, 30, 20);

        auto metrics = raster.get_metrics();
        int baseline = static_cast<int>(metrics.ascent);

        raster.rasterize_glyph('A', target, 2, baseline);

        // Should have some non-zero pixels
        int nonzero = 0;
        for (auto b : buffer) {
            if (b > 0) ++nonzero;
        }
        CHECK(nonzero > 0);
    }

    TEST_CASE("rasterize_text bitmap") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto extents = raster.measure_text("Hi");
        int w = static_cast<int>(std::ceil(extents.width)) + 10;  // Extra margin
        int h = static_cast<int>(std::ceil(extents.height)) + 4;

        std::vector<uint8_t> buffer(static_cast<size_t>(w * h), 0);
        grayscale_target target(buffer.data(), w, h);

        float width = raster.rasterize_text("Hi", target, 2,
                                             static_cast<int>(extents.ascent));

        CHECK(width > 0);
        CHECK(width == doctest::Approx(extents.width).epsilon(1.0));

        // Verify pixels were written
        int nonzero = 0;
        for (auto b : buffer) {
            if (b > 0) ++nonzero;
        }
        CHECK(nonzero > 0);
    }

    TEST_CASE("rasterize_text ttf") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);

        auto extents = raster.measure_text("Hello");
        int w = static_cast<int>(std::ceil(extents.width)) + 10;
        int h = static_cast<int>(std::ceil(extents.height)) + 4;

        std::vector<uint8_t> buffer(static_cast<size_t>(w * h), 0);
        grayscale_target target(buffer.data(), w, h);

        float width = raster.rasterize_text("Hello", target, 2,
                                             static_cast<int>(extents.ascent));

        CHECK(width > 0);

        // Verify pixels were written
        int nonzero = 0;
        for (auto b : buffer) {
            if (b > 0) ++nonzero;
        }
        CHECK(nonzero > 0);

        // TTF should have antialiased pixels
        bool has_aa = false;
        for (auto b : buffer) {
            if (b > 0 && b < 255) has_aa = true;
        }
        CHECK(has_aa);
    }

    TEST_CASE("rasterize_text empty") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        uint8_t buffer[100] = {0};
        grayscale_target target(buffer, 10, 10);

        float width = raster.rasterize_text("", target, 0, 5);
        CHECK(width == 0.0f);

        // No pixels should be written
        for (auto b : buffer) {
            CHECK(b == 0);
        }
    }

    TEST_CASE("rasterize_text with callback") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        struct callback_data {
            int count = 0;
            int last_x = 0;
        };
        callback_data cb_data;

        uint8_t buffer[100 * 20] = {0};
        grayscale_target target(buffer, 100, 20);

        auto callback = [](char32_t, int x, int, const glyph_metrics&, void* user) {
            auto* data = static_cast<callback_data*>(user);
            data->count++;
            data->last_x = x;
        };

        raster.rasterize_text("ABC", target, 10, 10, callback, &cb_data);

        CHECK(cb_data.count == 3);  // Three characters
        CHECK(cb_data.last_x > 10);  // Last character is to the right
    }

    TEST_CASE("measure_wrapped basic") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto single = raster.measure_text("Hello World");
        auto wrapped = raster.measure_wrapped("Hello World", 30.0f);

        // Wrapped should have more height (multiple lines)
        CHECK(wrapped.height >= single.height);
        // Wrapped width should not exceed max_width (or close to it)
        CHECK(wrapped.width <= single.width);
    }

    TEST_CASE("measure_wrapped newlines") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        auto two_lines = raster.measure_wrapped("Hello\nWorld", 1000.0f);
        auto one_line = raster.measure_text("Hello");

        // Two lines should have double the height
        CHECK(two_lines.height == doctest::Approx(2.0f * one_line.height).epsilon(0.1f));
    }

    TEST_CASE("kerning affects width") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(48.0f);  // Larger size for more noticeable kerning

        auto av = raster.measure_text("AV");
        auto aa = raster.measure_text("AA");

        // AV typically has negative kerning, so should be narrower
        // (This depends on the font having kerning data)
        CHECK(av.width <= aa.width);
    }

    // ========================================================================
    // Styling Tests
    // ========================================================================

    TEST_CASE("style default is normal") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));
        CHECK(raster.style() == text_style::normal);

        auto& render_style = raster.get_render_style();
        CHECK(!render_style.is_bold());
        CHECK(!render_style.is_italic());
        CHECK(!render_style.is_underlined());
        CHECK(!render_style.is_strikethrough());
    }

    TEST_CASE("set_style with flags") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        raster.set_style(text_style::bold);
        CHECK(raster.style() == text_style::bold);
        CHECK(raster.get_render_style().is_bold());
        CHECK(!raster.get_render_style().is_italic());

        raster.set_style(text_style::bold | text_style::italic);
        CHECK(raster.get_render_style().is_bold());
        CHECK(raster.get_render_style().is_italic());
    }

    TEST_CASE("set_style with render_style") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        render_style style;
        style.style = text_style::bold | text_style::underline;
        style.bold_strength = 3;
        style.italic_shear = 0.3f;

        raster.set_style(style);

        CHECK(raster.get_render_style().is_bold());
        CHECK(raster.get_render_style().is_underlined());
        CHECK(raster.get_render_style().bold_strength == 3);
        CHECK(raster.get_render_style().italic_shear == doctest::Approx(0.3f));
    }

    TEST_CASE("reset_style") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        raster.set_style(text_style::bold | text_style::italic);
        CHECK(raster.style() != text_style::normal);

        raster.reset_style();
        CHECK(raster.style() == text_style::normal);
    }

    TEST_CASE("bold ttf produces wider glyphs") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);

        // Render normal 'A'
        std::vector<uint8_t> normal_buf(50 * 40, 0);
        grayscale_target normal_target(normal_buf.data(), 50, 40);
        raster.rasterize_glyph('A', normal_target, 5, 30);

        int normal_pixels = 0;
        for (auto p : normal_buf) if (p > 0) normal_pixels++;

        // Render bold 'A'
        raster.set_style(text_style::bold);
        std::vector<uint8_t> bold_buf(50 * 40, 0);
        grayscale_target bold_target(bold_buf.data(), 50, 40);
        raster.rasterize_glyph('A', bold_target, 5, 30);

        int bold_pixels = 0;
        for (auto p : bold_buf) if (p > 0) bold_pixels++;

        // Bold should have more pixels due to horizontal spread
        CHECK(bold_pixels > normal_pixels);
    }

    TEST_CASE("bitmap fonts ignore bold/italic styling") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        text_rasterizer raster(std::move(source));

        // Render normal 'A'
        std::vector<uint8_t> normal_buf(30 * 20, 0);
        grayscale_target normal_target(normal_buf.data(), 30, 20);
        auto metrics = raster.get_metrics();
        raster.rasterize_glyph('A', normal_target, 2, static_cast<int>(metrics.ascent));

        // Render "bold" 'A' (should be same for bitmap)
        raster.set_style(text_style::bold);
        std::vector<uint8_t> bold_buf(30 * 20, 0);
        grayscale_target bold_target(bold_buf.data(), 30, 20);
        raster.rasterize_glyph('A', bold_target, 2, static_cast<int>(metrics.ascent));

        // Should be identical for bitmap fonts
        CHECK(normal_buf == bold_buf);
    }

    TEST_CASE("underline renders horizontal line") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);
        raster.set_style(text_style::underline);

        std::vector<uint8_t> buf(100 * 40, 0);
        grayscale_target target(buf.data(), 100, 40);

        auto metrics = raster.get_metrics();
        raster.rasterize_text("Hi", target, 5, static_cast<int>(metrics.ascent) + 5);

        // Check that pixels exist below the baseline (where underline should be)
        int underline_y = static_cast<int>(metrics.ascent) + 5 + calc_underline_offset(metrics.descent);
        int underline_pixels = 0;
        for (int x = 0; x < 100; ++x) {
            if (buf[static_cast<size_t>(underline_y * 100 + x)] > 0) {
                underline_pixels++;
            }
        }

        CHECK(underline_pixels > 10);  // Should have a horizontal line
    }

    TEST_CASE("strikethrough renders through middle") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);
        raster.set_style(text_style::strikethrough);

        std::vector<uint8_t> buf(100 * 40, 0);
        grayscale_target target(buf.data(), 100, 40);

        auto metrics = raster.get_metrics();
        int baseline = static_cast<int>(metrics.ascent) + 5;
        raster.rasterize_text("Hi", target, 5, baseline);

        // Strikethrough should be above baseline (negative offset)
        int strike_y = baseline + calc_strikethrough_offset(metrics.ascent);
        int strike_pixels = 0;
        for (int x = 0; x < 100; ++x) {
            if (strike_y >= 0 && strike_y < 40 &&
                buf[static_cast<size_t>(strike_y * 100 + x)] > 0) {
                strike_pixels++;
            }
        }

        CHECK(strike_pixels > 10);  // Should have a horizontal line
    }

    TEST_CASE("combined styles work together") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        text_rasterizer raster(std::move(source));
        raster.set_size(24.0f);
        raster.set_style(text_style::bold | text_style::underline);

        std::vector<uint8_t> buf(100 * 40, 0);
        grayscale_target target(buf.data(), 100, 40);

        auto metrics = raster.get_metrics();
        raster.rasterize_text("Hi", target, 5, static_cast<int>(metrics.ascent) + 5);

        // Should have rendered something
        int total_pixels = 0;
        for (auto p : buf) if (p > 0) total_pixels++;
        CHECK(total_pixels > 0);
    }

    TEST_CASE("wrap_lines: newlines end lines, and are not part of them") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        text_rasterizer raster(font_source::from_bitmap(font));
        using lines = std::vector<std::string_view>;
        CHECK(raster.wrap_lines("Hello\nWorld", 0.0f) == lines{"Hello", "World"});
        CHECK(raster.wrap_lines("A\n\nB", 0.0f) == lines{"A", "", "B"});       // an empty line is a line
        CHECK(raster.wrap_lines("Hello\n", 0.0f) == lines{"Hello", ""});        // so is the text after the last newline
        CHECK(raster.wrap_lines("Hi  \n  there ", 0.0f) == lines{"Hi", "  there"}); // trailing spaces left out
        CHECK(raster.wrap_lines("", 100.0f).empty());
    }

    TEST_CASE("wrap_lines: at the last run of spaces that fits, else inside a word") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        text_rasterizer raster(font_source::from_bitmap(font));
        using lines = std::vector<std::string_view>;

        const float hello_world = raster.measure_text("Hello World").width;
        CHECK(raster.wrap_lines("Hello World", hello_world) == lines{"Hello World"});
        CHECK(raster.wrap_lines("Hello World", hello_world - 1.0f) == lines{"Hello", "World"});
        CHECK(raster.wrap_lines("Hello    World", hello_world - 1.0f) == lines{"Hello", "World"});
        CHECK(raster.wrap_lines("a b c d", raster.measure_text("a b").width) == lines{"a b", "c d"});

        // A word wider than a line breaks between characters; no line is wider than asked, nothing is lost
        const std::string_view word = "Supercalifragilistic";
        const float narrow = raster.measure_text("Super").width;
        const auto pieces = raster.wrap_lines(word, narrow);
        CHECK(pieces.size() > 2);
        std::string joined;
        for (const auto piece : pieces) {
            CHECK(raster.measure_text(piece).width <= narrow);
            CHECK(!piece.empty());
            joined += piece;
        }
        CHECK(joined == word);

        // A moved word wider than a line breaks again on its new line
        const auto moved = raster.wrap_lines("Hi Supercalifragilistic", narrow);
        REQUIRE(moved.size() > 2);
        CHECK(moved[0] == "Hi");
        for (const auto piece : moved) {
            CHECK(raster.measure_text(piece).width <= narrow);
        }
    }

    TEST_CASE("measure_wrapped measures wrap_lines' lines") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        text_rasterizer raster(font_source::from_bitmap(font));
        const std::string_view text = "The quick brown fox\njumps over the lazy dog";
        const float max_width = raster.measure_text("The quick brown").width;
        const auto lines = raster.wrap_lines(text, max_width);
        REQUIRE(lines.size() == 4);
        float widest = 0.0f;
        for (const auto line : lines) {
            widest = std::max(widest, raster.measure_text(line).width);
        }
        const auto extents = raster.measure_wrapped(text, max_width);
        CHECK(extents.width == doctest::Approx(widest));
        CHECK(extents.height == doctest::Approx(4.0f * raster.line_height()));
    }

    TEST_CASE("decorations write only inside the target") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        text_rasterizer raster(font_source::from_bitmap(font));
        render_style style;
        style.style = text_style::underline | text_style::strikethrough;
        style.underline_thickness = 2;
        raster.set_style(style);

        // Counts the writes outside a 30x12 target
        struct counting_target {
            int outside = 0;
            int inside = 0;
            void put_pixel(int x, int y, std::uint8_t) {
                (x < 0 || y < 0 || x >= 30 || y >= 12 ? outside : inside)++;
            }
            [[nodiscard]] int width() const { return 30; }
            [[nodiscard]] int height() const { return 12; }
        };
        // The text runs off the left and right edges; its underline below the bottom one
        for (const int x : {-25, 10}) {
            for (const int y : {6, 11}) {
                CAPTURE(x);
                CAPTURE(y);
                counting_target target;
                (void)raster.rasterize_text("Hello World", target, x, y);
                CHECK(target.outside == 0);
                CHECK(target.inside > 0);
            }
        }
    }

    TEST_CASE("a glyph's strikethrough is as thick as the text's") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        text_rasterizer raster(font_source::from_bitmap(font));
        render_style style;
        style.style = text_style::strikethrough;
        style.underline_thickness = 1;
        style.strikethrough_thickness = 3;
        raster.set_style(style);

        // A space draws no ink of its own: what is drawn is the strikethrough
        const auto rows_drawn = [&raster](bool whole_text) {
            std::vector<std::uint8_t> buffer(40 * 40, 0);
            grayscale_target target(buffer.data(), 40, 40);
            if (whole_text) {
                (void)raster.rasterize_text(" ", target, 5, 30);
            } else {
                raster.rasterize_glyph(U' ', target, 5, 30);
            }
            int rows = 0;
            for (int y = 0; y < 40; ++y) {
                bool any = false;
                for (int x = 0; x < 40; ++x) {
                    any = any || buffer[static_cast<std::size_t>(y * 40 + x)] != 0;
                }
                rows += any ? 1 : 0;
            }
            return rows;
        };
        CHECK(rows_drawn(false) == 3);
        CHECK(rows_drawn(true) == 3);
    }
}
