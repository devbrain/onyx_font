/**
 * @file bitmap_font.hh
 * @brief Bitmap (raster) font representation and rendering support.
 *
 * This file provides the bitmap_font class for working with fixed-size
 * raster fonts. Most store glyphs as 1-bit per pixel bitmaps, suitable for
 * retro-style graphics, terminal emulators, and embedded systems; game fonts
 * may store 2-, 4- or 8-bit palette indices (see bitmap_view::value).
 *
 * @section coord_system Coordinate System
 *
 * The coordinate system uses screen coordinates:
 * - Origin (0,0) is at top-left of the glyph bounding box
 * - X increases rightward
 * - Y increases downward
 * - Baseline is at Y = ascent (from top of cell)
 *
 * @code
 *          +------------------+  <- Y = 0 (top of cell)
 *          |   internal       |
 *          |   leading        |  <- Space for accents (diacritics)
 *          +------------------+  <- Y = internal_leading
 *          |                  |
 *          |   A   A   M M    |  <- Glyph body (ascender region)
 *          |  A A  A   MMM    |
 *          | AAAA  AAAA M M   |
 *          | A  A  A  A M M   |
 *          +------------------+  <- Y = ascent (BASELINE)
 *          |   g     p        |  <- Descender region (g, p, y, etc.)
 *          |   g     p        |
 *          +------------------+  <- Y = pixel_height
 * @endcode
 *
 * @section abc_model ABC Spacing Model
 *
 * Each glyph uses the ABC spacing model for precise character positioning:
 *
 * @code
 *   |<-- A -->|<---- B ---->|<-- C -->|
 *   |         |             |         |
 *   | bearing | glyph width | bearing |
 *   | (left)  |   (black)   | (right) |
 * @endcode
 *
 * - **A-space**: Distance from current pen position to left edge of glyph
 *   (can be negative for overhanging glyphs like 'j' or italic chars)
 * - **B-space**: Width of the glyph's black pixels (bitmap width)
 * - **C-space**: Distance from right edge of glyph to next character position
 *   (can be negative for kerning effects)
 *
 * Total character advance = A + B + C
 *
 * @section render_example Rendering Example
 *
 * @code{.cpp}
 * // Render a text string
 * int pen_x = start_x;
 * int pen_y = start_y;  // Top of text line
 *
 * for (unsigned char byte : text) {
 *     char32_t ch = byte;  // a glyph code: a byte in the font's charset
 *     if (!font.has_glyph(ch)) {
 *         ch = font.get_default_char();
 *     }
 *
 *     const auto& spacing = font.get_spacing(ch);
 *     bitmap_view glyph = font.get_glyph(ch);
 *
 *     // Apply A-space (left side bearing)
 *     if (spacing.a_space) {
 *         pen_x += *spacing.a_space;
 *     }
 *
 *     // Draw the glyph
 *     for (uint16_t y = 0; y < glyph.height(); ++y) {
 *         for (uint16_t x = 0; x < glyph.width(); ++x) {
 *             if (glyph.pixel(x, y)) {
 *                 draw_pixel(pen_x + x, pen_y + y, color);
 *             }
 *         }
 *     }
 *
 *     // Advance pen position
 *     pen_x += spacing.b_space.value_or(glyph.width());
 *
 *     // Apply C-space (right side bearing)
 *     if (spacing.c_space) {
 *         pen_x += *spacing.c_space;
 *     }
 * }
 * @endcode
 *
 * @section line_spacing Line Spacing
 *
 * For multi-line text:
 * @code{.cpp}
 * int line_height = metrics.pixel_height + metrics.external_leading;
 * pen_y += line_height;  // Move to next line
 * @endcode
 *
 * @author Igor
 * @date 11/12/2025
 */

#pragma once

#include <onyx_font/export.h>
#include <onyx_font/charset.hh>
#include <string>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include <onyx_font/utils/bitmap_glyphs_storage.hh>

namespace onyx_font {
    namespace internal {
        struct win_bitmap_fon_loader;
        struct gem_font_loader;
    }

    struct font_converter;
    struct font_factory;

    /**
     * @brief One entry of a bitmap font's code map: the glyph a code shows.
     *
     * @see bitmap_font::get_codes()
     */
    struct ONYX_FONT_EXPORT code_glyph {
        char32_t code = 0;        ///< Glyph code (a byte in the charset, a code point for charset::unicode)
        std::uint32_t glyph = 0;  ///< Glyph index (see bitmap_font::get_glyph_at)

        friend bool operator==(const code_glyph&, const code_glyph&) = default;
    };

    /**
     * @brief Font-level metrics for text layout and rendering.
     *
     * These metrics describe the vertical dimensions and typical character
     * widths for a font. They are used for calculating line heights,
     * baseline positions, and text layout.
     *
     * @see bitmap_font::get_metrics()
     */
    struct ONYX_FONT_EXPORT font_metrics {
        /**
         * @brief Distance from top of character cell to baseline.
         *
         * The ascent includes internal leading (space for accents).
         * Characters like 'A', 'M', 'x' have their tops near Y = internal_leading
         * and their bottoms at Y = ascent (the baseline).
         */
        std::uint16_t ascent = 0;

        /**
         * @brief Total height of character cell in pixels.
         *
         * This is the complete height from top to bottom, including
         * space for ascenders, descenders, and any internal/external leading.
         * Use this for calculating text bounds and line heights.
         */
        std::uint16_t pixel_height = 0;

        /**
         * @brief Space reserved for accent marks within the ascent.
         *
         * This is the vertical space at the top of the character cell
         * reserved for diacritical marks (accents, umlauts, etc.).
         * The main glyph body starts at Y = internal_leading.
         */
        std::uint16_t internal_leading = 0;

        /**
         * @brief Recommended extra spacing between lines.
         *
         * This is additional vertical space to add between lines of text
         * for improved readability. Total line height should be:
         * `pixel_height + external_leading`
         */
        std::uint16_t external_leading = 0;

        /**
         * @brief Average character width in pixels.
         *
         * Typically calculated from lowercase letters. Useful for
         * estimating text width before rendering, or for fixed-width
         * layout calculations.
         */
        std::uint16_t avg_width = 0;

        /**
         * @brief Maximum character width in pixels.
         *
         * The width of the widest character in the font.
         * Useful for buffer allocation and worst-case layout calculations.
         */
        std::uint16_t max_width = 0;
    };

    /**
     * @brief Per-glyph ABC spacing for precise character positioning.
     *
     * The ABC spacing model defines how characters are positioned relative
     * to each other. Each component is optional - if not present, use
     * default values based on glyph dimensions.
     *
     * @see bitmap_font::get_spacing()
     */
    struct ONYX_FONT_EXPORT glyph_spacing {
        /**
         * @brief Left side bearing (A-space).
         *
         * Distance from current pen position to the left edge of the glyph bitmap.
         * - Positive: adds space before the glyph
         * - Negative: glyph overhangs to the left (e.g., italic 'f', 'j')
         * - nullopt: use 0 as default
         */
        std::optional<std::int16_t> a_space;

        /**
         * @brief Glyph bitmap width (B-space).
         *
         * The width of the actual glyph bitmap in pixels.
         * This is the "black width" - the area that may contain ink.
         * - nullopt: use the glyph's bitmap width
         */
        std::optional<std::uint16_t> b_space;

        /**
         * @brief Right side bearing (C-space).
         *
         * Distance from the right edge of the glyph bitmap to the next
         * character's starting position.
         * - Positive: adds space after the glyph
         * - Negative: next character overlaps (kerning effect)
         * - nullopt: use 0 as default
         */
        std::optional<std::int16_t> c_space;
    };

    /**
     * @brief Bitmap font containing raster glyph data.
     *
     * A bitmap font stores characters as fixed-size raster images, usually
     * 1 bit per pixel; game fonts may store 2-, 4- or 8-bit palette indices
     * with one transparent value (see get_bits_per_pixel, get_transparent).
     *
     * @section codes Glyph Codes
     *
     * A glyph code is a byte in the font's charset, or a Unicode code point
     * for charset::unicode. Most fonts have one glyph per code from
     * get_first_char() to get_last_char(). Fonts built with a code map (more
     * than 256 codes, or codes sharing glyphs) have glyphs for the codes in
     * the map only; get_codes() lists the codes of any font with their glyph
     * indices, and get_glyph_at()/get_spacing_at() read a glyph by index.
     *
     * Bitmap fonts are:
     * - Fast to render (simple bit operations)
     * - Memory efficient for small sizes
     * - Pixel-perfect at their native size
     * - Not scalable (appear blocky when enlarged)
     *
     * Common sources:
     * - Windows .FON files (NE/PE executables with font resources)
     * - Raw BIOS font dumps (VGA 8x8, 8x14, 8x16)
     * - Converted from vector or TrueType fonts via font_converter
     *
     * @section usage_example Usage Example
     *
     * @code{.cpp}
     * // Load a bitmap font
     * auto data = read_file("vgasys.fon");
     * auto fonts = font_factory::load_all_bitmaps(data);
     *
     * if (!fonts.empty()) {
     *     const auto& font = fonts[0];
     *
     *     // Get font information
     *     std::cout << "Font: " << font.get_name() << "\n";
     *     std::cout << "Height: " << font.get_metrics().pixel_height << "\n";
     *
     *     // Render a character
     *     bitmap_view glyph = font.get_glyph('A');
     *     for (uint16_t y = 0; y < glyph.height(); ++y) {
     *         for (uint16_t x = 0; x < glyph.width(); ++x) {
     *             std::cout << (glyph.pixel(x, y) ? '#' : ' ');
     *         }
     *         std::cout << '\n';
     *     }
     * }
     * @endcode
     *
     * @see font_factory For loading bitmap fonts from various formats
     * @see font_converter For converting vector/TTF fonts to bitmap
     * @see bitmap_view For accessing glyph pixel data
     */
    class ONYX_FONT_EXPORT bitmap_font {
        friend struct internal::win_bitmap_fon_loader;
        friend struct internal::gem_font_loader;
        friend struct font_converter;
        friend struct font_factory;

    public:
        /**
         * @brief Construct an empty bitmap font.
         *
         * Creates an uninitialized font with no glyphs.
         * Use font_factory to load fonts from files.
         */
        bitmap_font();

        /**
         * @brief Construct a bitmap font from components.
         *
         * Public constructor for use by custom font decoders and loaders
         * that need to build bitmap_font objects from parsed data. The font
         * has one glyph per code from first_char to last_char.
         *
         * @param name Font display name
         * @param first_char First character code in the font
         * @param last_char Last character code in the font (above 0xFF for charset::unicode only)
         * @param default_char Fallback character for missing glyphs
         * @param break_char Word break character (typically space)
         * @param metrics Font-level metrics (height, ascent, etc.)
         * @param spacing Per-glyph ABC spacing (size must be last_char - first_char + 1)
         * @param storage Glyph bitmap storage (must contain same number of glyphs as spacing)
         * @param encoding Character set of the glyph codes
         * @throws std::runtime_error if the sizes do not match or the codes do not fit the charset
         */
        bitmap_font(std::string name,
                    char32_t first_char,
                    char32_t last_char,
                    char32_t default_char,
                    char32_t break_char,
                    font_metrics metrics,
                    std::vector<glyph_spacing> spacing,
                    bitmap_storage storage,
                    charset encoding = charset::latin1);

        /**
         * @brief Construct a bitmap font whose codes are given by a code map.
         *
         * For fonts with more than 256 codes, gaps in their codes, or codes
         * sharing a glyph (Red Alert 2's Unicode BitFont maps code points to
         * a few thousand glyphs). Only the codes in the map have glyphs.
         *
         * @param name Font display name
         * @param codes Each code and its glyph index; codes unique, in any order, at least one
         * @param default_char Fallback character for missing glyphs
         * @param break_char Word break character (typically space)
         * @param metrics Font-level metrics (height, ascent, etc.)
         * @param spacing Per-glyph ABC spacing, one per glyph in storage
         * @param storage Glyph bitmap storage
         * @param encoding Character set of the glyph codes (codes above 0xFF need charset::unicode)
         * @throws std::runtime_error if a code repeats, a glyph index is out of range,
         *         the sizes do not match or the codes do not fit the charset
         */
        bitmap_font(std::string name,
                    std::vector<code_glyph> codes,
                    char32_t default_char,
                    char32_t break_char,
                    font_metrics metrics,
                    std::vector<glyph_spacing> spacing,
                    bitmap_storage storage,
                    charset encoding = charset::unicode);

        /**
         * @brief Get the font's display name.
         * @return Font name (e.g., "System", "Courier", "Terminal")
         */
        [[nodiscard]] std::string get_name() const;

        /**
         * @brief Get the first character code in the font.
         * @return First valid character code (typically 0 or 32); the lowest code of a code map
         */
        [[nodiscard]] char32_t get_first_char() const;

        /**
         * @brief Get the last character code in the font.
         * @return Last valid character code (typically 255); the highest code of a code map
         */
        [[nodiscard]] char32_t get_last_char() const;

        /**
         * @brief Get the default character for missing glyphs.
         *
         * When a requested character is not in the font's range,
         * this character should be rendered instead.
         *
         * @return Default character code (typically '?' or a box glyph)
         */
        [[nodiscard]] char32_t get_default_char() const;

        /**
         * @brief Get the word break character.
         * @return Break character code (typically space, 0x20)
         */
        [[nodiscard]] char32_t get_break_char() const;

        /**
         * @brief Get the character set of the glyph codes.
         *
         * font_source uses it to find the glyph of a Unicode code point
         * (see encode_char).
         *
         * @return CP437 for the BIOS fonts, the file's charset for Windows fonts,
         *         unicode for fonts keyed by code point, else latin1
         */
        [[nodiscard]] charset get_charset() const;

        /**
         * @brief Bits per pixel of the glyphs: 1, or 2, 4, 8 for palette-index fonts.
         */
        [[nodiscard]] std::uint8_t get_bits_per_pixel() const;

        /**
         * @brief The pixel value that is not drawn (see bitmap_view::value).
         */
        [[nodiscard]] std::uint8_t get_transparent() const;

        /**
         * @brief Whether the font has a glyph for a code.
         */
        [[nodiscard]] bool has_glyph(char32_t ch) const;

        /**
         * @brief The index of the glyph a code shows.
         * @return The glyph index (see get_glyph_at), or nullopt if the font has no glyph for the code
         */
        [[nodiscard]] std::optional<std::size_t> find_glyph(char32_t ch) const;

        /**
         * @brief The number of glyphs (codes sharing a glyph count it once).
         */
        [[nodiscard]] std::size_t glyph_count() const;

        /**
         * @brief Every code of the font with its glyph index, ascending by code.
         */
        [[nodiscard]] std::vector<code_glyph> get_codes() const;

        /**
         * @brief Get font-level metrics.
         *
         * Returns metrics describing the font's vertical dimensions
         * and typical character widths.
         *
         * @return Reference to font metrics
         */
        [[nodiscard]] const font_metrics& get_metrics() const;

        /**
         * @brief Get spacing information for a character.
         *
         * Returns the ABC spacing values for positioning the character.
         *
         * @param ch Character code
         * @return Reference to glyph spacing data
         * @throws std::out_of_range if the font has no glyph for the code
         */
        [[nodiscard]] const glyph_spacing& get_spacing(char32_t ch) const;

        /**
         * @brief Spacing of a glyph by index.
         * @param glyph Glyph index, below glyph_count()
         * @throws std::out_of_range if the index is out of range
         */
        [[nodiscard]] const glyph_spacing& get_spacing_at(std::size_t glyph) const;

        /**
         * @brief Get the bitmap view for a character's glyph.
         *
         * Returns a view into the glyph's bitmap data. The view provides
         * access to individual pixels and row data.
         *
         * @param ch Character code
         * @return Bitmap view for accessing glyph pixels
         * @throws std::out_of_range if the font has no glyph for the code
         *
         * @see bitmap_view For pixel access methods
         */
        [[nodiscard]] bitmap_view get_glyph(char32_t ch) const;

        /**
         * @brief Bitmap of a glyph by index.
         * @param glyph Glyph index, below glyph_count()
         * @throws std::out_of_range if the index is out of range
         */
        [[nodiscard]] bitmap_view get_glyph_at(std::size_t glyph) const;

    private:
        std::string m_name;              ///< Font display name
        char32_t m_first_char{};         ///< First character in font
        char32_t m_last_char{};          ///< Last character in font
        char32_t m_default_char{};       ///< Fallback character
        char32_t m_break_char{};         ///< Word break character
        charset m_charset = charset::latin1; ///< Character set of the glyph codes

        font_metrics m_metrics;          ///< Font-level metrics
        std::vector<glyph_spacing> m_spacing;  ///< Per-glyph spacing
        bitmap_storage m_storage;        ///< Glyph bitmap storage
        std::vector<code_glyph> m_codes; ///< Code map, ascending by code; empty: glyph i shows first_char + i
    };
}
