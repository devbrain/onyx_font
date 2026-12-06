//
// Created by igor on 21/12/2025.
//
// Unit tests for glyph_cache
//

#include <doctest/doctest.h>
#include <onyx_font/text/glyph_cache.hh>
#include <onyx_font/text/text_renderer.hh>
#include <onyx_font/font_factory.hh>
#include <onyx_font/utils/bitmap_glyphs_storage.hh>
#include "test_data.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

using namespace onyx_font;
using namespace onyx_font::test;

namespace {
    constexpr int canvas_w = 400;
    constexpr int canvas_h = 120;

    // A bitmap font whose 'A' starts one pixel left of the pen (ABC spacing A = -1, B = 3, C = 2) and
    // whose 'B' is a lone bottom row; 'C' is blank
    bitmap_font abc_font() {
        bitmap_builder builder;
        (void)builder.add_glyph_from_fn(3, 4, [](auto, auto) { return true; });
        (void)builder.add_glyph_from_fn(2, 4, [](auto, auto y) { return y == 3; });
        (void)builder.add_glyph_from_fn(2, 4, [](auto, auto) { return false; });
        auto storage = std::move(builder).build();
        std::vector<glyph_spacing> spacing(3);
        spacing[0] = {std::int16_t{-1}, std::uint16_t{3}, std::int16_t{2}};
        font_metrics m;
        m.ascent = 3;
        m.pixel_height = 4;
        m.avg_width = 2;
        return {"abc", 'A', 'C', 'B', 'C', m, std::move(spacing), std::move(storage)};
    }

    // The text as the rasterizer draws it straight into a buffer, pen at (x, baseline y)
    using source_factory = std::function<font_source()>;

    std::vector<std::uint8_t> rasterized(const source_factory& make, float size, const render_style& style,
                                         std::string_view text, int x, int y) {
        text_rasterizer raster(make());
        raster.set_size(size);
        raster.set_style(style);
        std::vector<std::uint8_t> out(canvas_w * canvas_h, 0);
        grayscale_max_target target(out.data(), canvas_w, canvas_h);
        (void)raster.rasterize_text(text, target, x, y);
        return out;
    }

    // The same text drawn from a glyph cache: each cached picture copied to its place
    std::vector<std::uint8_t> cached(const source_factory& make, float size, const render_style& style,
                                     std::string_view text, int x, int y) {
        glyph_cache_config config;
        config.atlas_size = 128; // small pages, so the text spans several
        glyph_cache<memory_atlas> cache(make(), size, config);
        cache.set_style(style);
        text_renderer<memory_atlas> renderer(cache);
        std::vector<std::uint8_t> out(canvas_w * canvas_h, 0);
        renderer.draw_baseline(text, static_cast<float>(x), static_cast<float>(y),
            [&out](const memory_atlas& atlas, glyph_rect src, float dst_x, float dst_y) {
                const int left = static_cast<int>(std::lround(dst_x));
                const int top = static_cast<int>(std::lround(dst_y));
                for (int gy = 0; gy < src.h; ++gy) {
                    for (int gx = 0; gx < src.w; ++gx) {
                        const int px = left + gx;
                        const int py = top + gy;
                        if (px < 0 || px >= canvas_w || py < 0 || py >= canvas_h) continue;
                        auto& p = out[static_cast<std::size_t>(py * canvas_w + px)];
                        p = std::max(p, atlas.pixel(src.x + gx, src.y + gy));
                    }
                }
            });
        return out;
    }

    void check_cache_draws_as_rasterizer(const source_factory& make, float size, const render_style& style,
                                         std::string_view text) {
        const auto expected = rasterized(make, size, style, text, 20, 80);
        CHECK(std::any_of(expected.begin(), expected.end(), [](std::uint8_t p) { return p != 0; }));
        CHECK(cached(make, size, style, text, 20, 80) == expected);
    }
}

TEST_SUITE("glyph_cache") {

    TEST_CASE("atlas_surface concept") {
        // Verify memory_atlas satisfies the concept
        static_assert(atlas_surface<memory_atlas>);
    }

    TEST_CASE("memory_atlas basic") {
        memory_atlas atlas(64, 64);

        CHECK(atlas.width() == 64);
        CHECK(atlas.height() == 64);

        // Initially all zeros
        CHECK(atlas.pixel(0, 0) == 0);
        CHECK(atlas.pixel(32, 32) == 0);

        // Write some data
        uint8_t data[] = {100, 150, 200, 250};
        atlas.write_alpha(10, 10, 2, 2, data, 2);

        CHECK(atlas.pixel(10, 10) == 100);
        CHECK(atlas.pixel(11, 10) == 150);
        CHECK(atlas.pixel(10, 11) == 200);
        CHECK(atlas.pixel(11, 11) == 250);

        // Clear
        atlas.clear();
        CHECK(atlas.pixel(10, 10) == 0);
    }

    TEST_CASE("basic caching bitmap") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        // First access rasterizes
        const auto& glyph_A = cache.get('A');
        CHECK(glyph_A.rect.w > 0);
        CHECK(glyph_A.rect.h > 0);
        CHECK(glyph_A.advance_x > 0);

        // Second access returns cached
        const auto& glyph_A2 = cache.get('A');
        CHECK(&glyph_A == &glyph_A2);  // Same object
    }

    TEST_CASE("basic caching ttf") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            WARN("Arial TTF not available");
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 24.0f, config);

        const auto& glyph_A = cache.get('A');
        CHECK(glyph_A.rect.w > 0);
        CHECK(glyph_A.rect.h > 0);
        CHECK(glyph_A.advance_x > 0);

        // Second access returns same pointer
        const auto& glyph_A2 = cache.get('A');
        CHECK(&glyph_A == &glyph_A2);
    }

    TEST_CASE("pre_cache_ascii") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.pre_cache_ascii = true;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        // ASCII should be pre-cached
        CHECK(cache.is_cached('A'));
        CHECK(cache.is_cached('z'));
        CHECK(cache.is_cached('0'));
        CHECK(cache.is_cached(' '));
        CHECK(cache.is_cached('!'));
        CHECK(cache.is_cached('~'));
    }

    TEST_CASE("cache_string") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        CHECK(!cache.is_cached('H'));
        CHECK(!cache.is_cached('e'));

        cache.cache_string("Hello");

        CHECK(cache.is_cached('H'));
        CHECK(cache.is_cached('e'));
        CHECK(cache.is_cached('l'));
        CHECK(cache.is_cached('o'));
    }

    TEST_CASE("cache_range") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        CHECK(!cache.is_cached('A'));
        CHECK(!cache.is_cached('Z'));

        cache.cache_range('A', 'Z');

        for (char c = 'A'; c <= 'Z'; ++c) {
            CHECK(cache.is_cached(c));
        }
    }

    TEST_CASE("multiple atlases") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.atlas_size = 32;  // Very small atlas to force overflow
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        // Cache many glyphs to force multiple atlases
        cache.cache_range('A', 'Z');
        cache.cache_range('a', 'z');
        cache.cache_range('0', '9');

        CHECK(cache.atlas_count() >= 1);

        // All glyphs should still be retrievable
        for (char c = 'A'; c <= 'Z'; ++c) {
            CHECK(cache.is_cached(c));
            const auto& glyph = cache.get(c);
            CHECK(glyph.atlas_index < cache.atlas_count());
        }
    }

    TEST_CASE("atlas pixel data") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 24.0f, config);

        const auto& glyph = cache.get('A');
        const auto& atlas = cache.atlas(glyph.atlas_index);

        // Check that pixels were written to atlas
        bool has_pixels = false;
        for (int y = 0; y < glyph.rect.h; ++y) {
            for (int x = 0; x < glyph.rect.w; ++x) {
                if (atlas.pixel(glyph.rect.x + x, glyph.rect.y + y) > 0) {
                    has_pixels = true;
                }
            }
        }
        CHECK(has_pixels);
    }

    TEST_CASE("measure delegates to rasterizer") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache<memory_atlas> cache(std::move(source), 12.0f);

        auto extents = cache.measure("Hello");
        CHECK(extents.width > 0);
        CHECK(extents.height > 0);
    }

    TEST_CASE("metrics and line_height") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache<memory_atlas> cache(std::move(source), 12.0f);

        auto m = cache.metrics();
        CHECK(m.ascent > 0);
        CHECK(m.line_height > 0);

        CHECK(cache.line_height() == m.line_height);
    }

    TEST_CASE("space glyph has zero size but valid advance") {
        auto data = test_data::load_fon_helva();
        auto font = font_factory::load_bitmap(data, 0);
        auto source = font_source::from_bitmap(font);

        glyph_cache_config config;
        config.pre_cache_ascii = false;
        glyph_cache<memory_atlas> cache(std::move(source), 12.0f, config);

        const auto& space = cache.get(' ');

        // Space has advance but may have zero or small rect
        CHECK(space.advance_x > 0);
    }

    TEST_CASE("glyph bearings") {
        if (!test_data::file_exists(test_data::ttf_arial())) {
            return;
        }

        auto data = test_data::load_ttf_arial();
        ttf_font ttf(data);
        auto source = font_source::from_ttf(ttf);

        glyph_cache<memory_atlas> cache(std::move(source), 24.0f);

        const auto& glyph_A = cache.get('A');

        // 'A' typically has positive bearing_y (extends above baseline)
        CHECK(glyph_A.bearing_y > 0);
    }

    TEST_CASE("cached glyphs draw what the rasterizer draws: a bitmap font with ink left of the pen") {
        const auto font = abc_font();
        check_cache_draws_as_rasterizer([&font] { return font_source::from_bitmap(font); }, 4.0f, {}, "ABACAB");
    }

    TEST_CASE("cached glyphs draw what the rasterizer draws: a Windows bitmap font") {
        const auto data = test_data::load_fon_helva();
        const auto font = font_factory::load_bitmap(data, 0);
        check_cache_draws_as_rasterizer([&font] { return font_source::from_bitmap(font); }, 12.0f, {}, "Hijxy (fW), Tg!");
    }

    TEST_CASE("cached glyphs draw what the rasterizer draws: a vector font, plain and styled") {
        const auto data = test_data::load_bgi_litt();
        const auto font = font_factory::load_vector(data, 0);
        const auto source = [&font] { return font_source::from_vector(font); };
        check_cache_draws_as_rasterizer(source, 30.0f, {}, "Hijxy (fW), Tg!");
        render_style bold_italic;
        bold_italic.style = text_style::bold | text_style::italic;
        check_cache_draws_as_rasterizer(source, 30.0f, bold_italic, "Hijxy (fW), Tg!");
    }

    TEST_CASE("cached glyphs draw what the rasterizer draws: TrueType, plain, monochrome and styled") {
        REQUIRE(test_data::file_exists(test_data::ttf_arial()));
        const auto data = test_data::load_ttf_arial();
        const auto source = [&data] { return font_source::from_ttf_bytes(data); };
        REQUIRE(source().is_valid());
        check_cache_draws_as_rasterizer(source, 24.0f, {}, "Hijxy (fW), Tg!");
        render_style bold_italic;
        bold_italic.style = text_style::bold | text_style::italic;
        check_cache_draws_as_rasterizer(source, 24.0f, bold_italic, "Hijxy (fW), Tg!");
        const auto monochrome = [&data] {
            auto s = font_source::from_ttf_bytes(data);
            s.set_monochrome(true);
            return s;
        };
        check_cache_draws_as_rasterizer(monochrome, 13.0f, {}, "Hijxy (fW), Tg!");
    }
}
