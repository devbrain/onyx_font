/**
 * @file glyph_cache.hh
 * @brief Glyph cache with texture atlas for efficient real-time rendering.
 *
 * This file provides the glyph_cache class template, which manages a
 * texture atlas of pre-rasterized glyphs. This is the preferred approach
 * for GPU-accelerated text rendering where rasterizing on-the-fly is
 * too slow.
 *
 * @section cache_overview Overview
 *
 * The glyph cache provides:
 * - Automatic rasterization on first access
 * - Efficient atlas packing with row-based algorithm
 * - Multiple atlas pages when needed
 * - Pre-caching for ASCII and custom character sets
 * - Thread safety notes for multi-threaded applications
 *
 * @section cache_architecture Architecture
 *
 * @code
 * +-------------------+     +------------------+
 * | font_source       | --> | text_rasterizer  |
 * +-------------------+     +------------------+
 *                                   |
 *                                   v
 *                           +-------+--------+
 *                           |  glyph_cache   |
 *                           +-------+--------+
 *                                   |
 *              +--------------------+--------------------+
 *              |                    |                    |
 *              v                    v                    v
 *         +--------+           +--------+           +--------+
 *         | Atlas 0|           | Atlas 1|           | Atlas N|
 *         +--------+           +--------+           +--------+
 * @endcode
 *
 * @section cache_usage Usage Examples
 *
 * @subsection cache_create Creating a Cache
 *
 * @code{.cpp}
 * ttf_font font(data);
 * auto source = font_source::from_ttf(font);
 *
 * glyph_cache_config config;
 * config.atlas_size = 1024;  // Larger texture
 * config.pre_cache_ascii = true;
 *
 * glyph_cache<memory_atlas> cache(std::move(source), 24.0f, config);
 * @endcode
 *
 * @subsection cache_render Rendering Text
 *
 * @code{.cpp}
 * for (char32_t cp : utf8_view(text)) {
 *     const auto& glyph = cache.get(cp);
 *
 *     // Get source rectangle in atlas
 *     const auto& atlas = cache.atlas(glyph.atlas_index);
 *     glyph_rect src = glyph.rect;
 *
 *     // Draw (e.g., with GPU quad)
 *     draw_textured_quad(atlas.data(), src, dst_x, dst_y);
 *
 *     dst_x += glyph.advance_x;
 * }
 * @endcode
 *
 * @author Igor
 * @date 21/12/2025
 */

#pragma once

#include <cstddef>
#include <onyx_font/export.h>
#include <onyx_font/text/types.hh>
#include <onyx_font/text/text_rasterizer.hh>
#include <onyx_font/text/atlas_surface.hh>
#include <onyx_font/text/utf8.hh>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace onyx_font {
    /**
     * @brief Information about a cached glyph.
     *
     * Contains all the data needed to render a glyph from the atlas:
     * position in atlas, bearings for positioning, and advance width.
     */
    struct cached_glyph {
        int atlas_index = 0;   ///< Index of atlas containing this glyph
        glyph_rect rect;       ///< Position and size within the atlas
        float bearing_x = 0;   ///< Pen to the picture's left edge, in whole pixels
        float bearing_y = 0;   ///< Baseline up to the picture's top edge, in whole pixels
        float advance_x = 0;   ///< Horizontal advance to next glyph
    };

    /**
     * @brief Configuration for glyph cache.
     *
     * Controls atlas size, padding between glyphs, and pre-caching behavior.
     */
    struct glyph_cache_config {
        /**
         * @brief Atlas texture size (square).
         *
         * Larger atlases mean fewer texture switches but more memory.
         * Common values: 256, 512, 1024, 2048.
         */
        int atlas_size = 512;

        /**
         * @brief Pixels of padding between glyphs.
         *
         * Prevents texture bleeding when using bilinear filtering.
         * 1 pixel is usually sufficient; use 2 for extra safety.
         */
        int padding = 1;

        /**
         * @brief Pre-cache ASCII characters (32-126) on creation.
         *
         * Set to true for English/ASCII text to avoid cache misses
         * during rendering. Set to false for non-ASCII or when you
         * want to control pre-caching manually.
         */
        bool pre_cache_ascii = true;
    };

    /**
     * @brief Glyph cache with texture atlas.
     *
     * Automatically rasterizes and caches glyphs on first access.
     * Provides efficient lookup for subsequent accesses using a
     * hash map from codepoint to cached glyph data.
     *
     * @tparam Surface Atlas surface type (must satisfy atlas_surface concept)
     *
     * @warning This class is NOT thread-safe. The get() method modifies
     *          internal state (caches new glyphs). If used from multiple
     *          threads, external synchronization is required.
     *
     * @section glyph_cache_example Complete Example
     *
     * @code{.cpp}
     * // Create cache
     * ttf_font font(data);
     * glyph_cache<memory_atlas> cache(
     *     font_source::from_ttf(font),
     *     24.0f,  // 24px
     *     {.atlas_size = 512, .pre_cache_ascii = true}
     * );
     *
     * // Pre-cache additional characters
     * cache.cache_string("éàü");  // Extended Latin
     * cache.cache_range(0x4E00, 0x4E20);  // Some CJK
     *
     * // Render text
     * float x = 10.0f;
     * for (char32_t cp : utf8_view("Hello")) {
     *     const auto& g = cache.get(cp);
     *     // Draw g.rect from cache.atlas(g.atlas_index) at (x + g.bearing_x, y - g.bearing_y)
     *     x += g.advance_x;
     * }
     * @endcode
     */
    template<atlas_surface Surface>
    class glyph_cache {
    public:
        /**
         * @brief Create cache for a font at a specific size.
         *
         * @param source Font source to rasterize from (moves ownership)
         * @param size Pixel height for rasterization
         * @param config Cache configuration
         */
        glyph_cache(font_source source, float size,
                    glyph_cache_config config = {})
            : m_rasterizer(std::move(source))
              , m_config(config) {
            m_rasterizer.set_size(size);

            // Create first atlas
            add_atlas();

            // Pre-cache ASCII if requested
            if (m_config.pre_cache_ascii) {
                cache_range(32, 126);
            }
        }

        /**
         * @brief Get cached glyph (rasterizes and caches if not present).
         *
         * Returns information about the glyph, rasterizing it to the
         * atlas if not already cached.
         *
         * @param codepoint Unicode codepoint
         * @return Reference to cached glyph info
         *
         * @warning Not thread-safe. May modify internal state.
         */
        const cached_glyph& get(char32_t codepoint) {
            auto it = m_cache.find(codepoint);
            if (it != m_cache.end()) {
                return it->second;
            }
            return cache_glyph(codepoint);
        }

        /**
         * @brief Check if glyph is already cached.
         *
         * @param codepoint Unicode codepoint
         * @return true if glyph is in cache
         */
        [[nodiscard]] bool is_cached(char32_t codepoint) const noexcept {
            return m_cache.find(codepoint) != m_cache.end();
        }

        /**
         * @brief Pre-cache a range of characters.
         *
         * @param first First codepoint (inclusive)
         * @param last Last codepoint (inclusive)
         */
        void cache_range(char32_t first, char32_t last) {
            for (char32_t cp = first; cp <= last; ++cp) {
                if (!is_cached(cp)) {
                    cache_glyph(cp);
                }
            }
        }

        /**
         * @brief Pre-cache all characters in a string.
         *
         * @param utf8_text UTF-8 encoded text
         */
        void cache_string(std::string_view utf8_text) {
            for (char32_t cp : utf8_view(utf8_text)) {
                if (!is_cached(cp)) {
                    cache_glyph(cp);
                }
            }
        }

        /**
         * @brief Get number of atlas pages.
         * @return Number of atlas surfaces
         */
        [[nodiscard]] int atlas_count() const noexcept {
            return static_cast<int>(m_atlases.size());
        }

        /**
         * @brief Get atlas surface by index.
         *
         * @param index Atlas index (0 to atlas_count() - 1)
         * @return Reference to atlas surface
         * @throws std::out_of_range if index is invalid
         */
        [[nodiscard]] const Surface& atlas(int index) const {
            if (index < 0 || static_cast<std::size_t>(index) >= m_atlases.size()) {
                throw std::out_of_range("atlas index out of range");
            }
            return m_atlases[static_cast<std::size_t>(index)];
        }

        /**
         * @brief Get the underlying rasterizer.
         *
         * Useful for measurement without accessing cached glyphs.
         *
         * @return Reference to text rasterizer
         */
        [[nodiscard]] const text_rasterizer& rasterizer() const noexcept {
            return m_rasterizer;
        }

        /**
         * @brief Set text style for rendering.
         *
         * Changes the style used for glyph rasterization. This clears
         * the glyph cache since existing glyphs were rendered with the
         * old style.
         *
         * @param style New text style flags
         */
        void set_style(text_style style) {
            if (m_rasterizer.style() != style) {
                m_rasterizer.set_style(style);
                clear();
            }
        }

        /**
         * @brief Set detailed render style.
         *
         * @param style Render style with fine-grained options
         */
        void set_style(const render_style& style) {
            m_rasterizer.set_style(style);
            clear();
        }

        /**
         * @brief Get current text style.
         * @return Current style flags
         */
        [[nodiscard]] text_style style() const noexcept {
            return m_rasterizer.style();
        }

        /**
         * @brief Clear the glyph cache.
         *
         * Removes all cached glyphs but keeps atlas textures allocated.
         * Call this after changing style or when memory needs to be freed.
         */
        void clear() {
            m_cache.clear();
            m_atlases.clear();
            add_atlas();
            if (m_config.pre_cache_ascii) {
                cache_range(32, 126);
            }
        }

        /**
         * @brief Measure text (delegates to rasterizer).
         *
         * @param text UTF-8 encoded text
         * @return Text extents
         */
        [[nodiscard]] text_extents measure(std::string_view text) const {
            return m_rasterizer.measure_text(text);
        }

        /**
         * @brief Get font metrics.
         * @return Scaled font metrics
         */
        [[nodiscard]] scaled_metrics metrics() const noexcept {
            return m_rasterizer.get_metrics();
        }

        /**
         * @brief Get line height.
         * @return Line height in pixels
         */
        [[nodiscard]] float line_height() const noexcept {
            return m_rasterizer.line_height();
        }

    private:
        text_rasterizer m_rasterizer;
        glyph_cache_config m_config;
        std::vector<Surface> m_atlases;
        std::unordered_map<char32_t, cached_glyph> m_cache;

        // Packing state for current atlas
        int m_pack_x = 0;
        int m_pack_y = 0;
        int m_row_height = 0;

        /// Add a new atlas page
        void add_atlas() {
            m_atlases.emplace_back(m_config.atlas_size, m_config.atlas_size);
            m_pack_x = m_config.padding;
            m_pack_y = m_config.padding;
            m_row_height = 0;
        }

        /// A glyph's pixels, and where they lie relative to the pen on the baseline (y down)
        struct glyph_ink {
            int left = 0;   ///< Pen to the left edge of the pixels
            int top = 0;    ///< Baseline to the top edge of the pixels (negative above it)
            int w = 0;
            int h = 0;
            std::vector<uint8_t> pixels; ///< w x h coverage values
        };

        /**
         * @brief Draw a glyph and keep the pixels it covers.
         *
         * Its place is taken from what is drawn, not from its metrics: those only estimate where styled,
         * decorated and antialiased glyphs reach. The glyph is drawn around the pen into a scratch area made from
         * the metrics' box plus a margin; while its pixels touch the area's edge, the margin doubles and it is
         * drawn again, so nothing is cut off. An area grown past four atlas pages gives up: such a glyph cannot
         * be cached whole anyway.
         */
        glyph_ink rasterize_ink(char32_t codepoint, const glyph_metrics& metrics) const {
            const int box_left = static_cast<int>(std::floor(metrics.bearing_x));
            const int box_top = -static_cast<int>(std::ceil(metrics.bearing_y));
            const int box_w = std::max(0, static_cast<int>(std::ceil(metrics.width)));
            const int box_h = std::max(0, static_cast<int>(std::ceil(metrics.height)));
            const int limit = 4 * m_config.atlas_size;
            int margin = std::max(4, static_cast<int>(std::ceil(m_rasterizer.size() / 4.0f)));

            for (;;) {
                const int left = box_left - margin;
                const int top = box_top - margin;
                const int w = box_w + 2 * margin;
                const int h = box_h + 2 * margin;
                std::vector<uint8_t> area(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
                grayscale_max_target target(area.data(), w, h);
                m_rasterizer.rasterize_glyph(codepoint, target, -left, -top);

                int min_x = w, min_y = h, max_x = -1, max_y = -1;
                for (int y = 0; y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        if (area[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                 static_cast<std::size_t>(x)] != 0) {
                            min_x = std::min(min_x, x);
                            min_y = std::min(min_y, y);
                            max_x = std::max(max_x, x);
                            max_y = std::max(max_y, y);
                        }
                    }
                }
                if (max_x < 0) {
                    return {}; // nothing drawn
                }
                const bool touches_edge = min_x == 0 || min_y == 0 || max_x == w - 1 || max_y == h - 1;
                if (touches_edge && w < limit && h < limit) {
                    margin *= 2;
                    continue;
                }

                glyph_ink ink;
                ink.left = left + min_x;
                ink.top = top + min_y;
                ink.w = max_x - min_x + 1;
                ink.h = max_y - min_y + 1;
                ink.pixels.resize(static_cast<std::size_t>(ink.w) * static_cast<std::size_t>(ink.h));
                for (int y = 0; y < ink.h; ++y) {
                    const auto* row = area.data() + static_cast<std::size_t>(min_y + y) * static_cast<std::size_t>(w) +
                                      static_cast<std::size_t>(min_x);
                    std::copy(row, row + ink.w,
                              ink.pixels.begin() + static_cast<std::ptrdiff_t>(y) * ink.w);
                }
                return ink;
            }
        }

        /// Rasterize and cache a single glyph
        cached_glyph& cache_glyph(char32_t codepoint) {
            const auto metrics = m_rasterizer.measure_glyph(codepoint);
            const glyph_ink ink = rasterize_ink(codepoint, metrics);

            cached_glyph glyph;
            glyph.advance_x = metrics.advance_x;

            // A glyph that draws nothing (a space) has no picture, only its advance
            if (ink.w == 0 || ink.h == 0) {
                return m_cache.emplace(codepoint, glyph).first->second;
            }

            // The picture must fit an empty page inside its padding; a larger glyph keeps its top-left part
            const int max_side = std::max(1, m_config.atlas_size - 2 * m_config.padding);
            const int glyph_w = std::min(ink.w, max_side);
            const int glyph_h = std::min(ink.h, max_side);

            int padded_w = glyph_w + m_config.padding;
            int padded_h = glyph_h + m_config.padding;

            // Check if glyph fits in current row
            if (m_pack_x + padded_w > m_config.atlas_size) {
                // Move to next row
                m_pack_x = m_config.padding;
                m_pack_y += m_row_height + m_config.padding;
                m_row_height = 0;
            }

            // Check if we need a new atlas
            if (m_pack_y + padded_h > m_config.atlas_size) {
                add_atlas();
            }

            int atlas_index = static_cast<int>(m_atlases.size()) - 1;
            int glyph_x = m_pack_x;
            int glyph_y = m_pack_y;

            m_atlases[static_cast<std::size_t>(atlas_index)].write_alpha(
                glyph_x, glyph_y, glyph_w, glyph_h,
                ink.pixels.data(), ink.w
            );

            // Update packing state
            m_pack_x += padded_w;
            m_row_height = std::max(m_row_height, padded_h);

            glyph.atlas_index = atlas_index;
            glyph.rect = {glyph_x, glyph_y, glyph_w, glyph_h};
            glyph.bearing_x = static_cast<float>(ink.left);
            glyph.bearing_y = static_cast<float>(-ink.top);

            return m_cache.emplace(codepoint, glyph).first->second;
        }
    };
} // namespace onyx_font
