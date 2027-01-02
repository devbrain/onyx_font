/**
 * @file spx_font.hh
 * @brief Embedded fonts of the SPX Library, Scott D. Ramsay's VGA game library for Turbo Pascal (1993).
 *
 * Provides the seven fonts of the SPX Library 3.0's font demo, DEMO12, byte for byte as the .SFN
 * files its font archive FONTS.SPL holds, each named after its file: SCIFI.SFN is scifi.
 *
 * An SFN file is 256 offsets from its start, one a code, 0 for a code without a glyph; at each, a
 * sprite in SPX's VSP format: a width, a height and a byte a pixel, 0 transparent. The pixels
 * are palette indices: SCIFI shades its glyphs in 14 of them, the others draw in one.
 *
 * The fonts space as SPX_SFN drew them: a glyph moves the pen by its ink's rightmost column plus
 * 2, a glyph without ink by its width plus 1. The fonts without a space get one as wide as half
 * their widest glyph, rounded up: SPX_SFN moved the pen so far for a space it had no glyph for.
 * It moved the pen by nothing for any other code a font lacks; those stay without a glyph here.
 *
 * SPX30.TXT says "The SPX Library Copyright 1993 Scott D. Ramsay", a shareware library, and asks
 * that it be passed on with all its files. The fonts are here unmodified, with that credit. They
 * read with the "spx_sfn" decoder of the font_registry.
 *
 * @code{.cpp}
 * #include <onyx_font/spx_font.hh>
 *
 * const auto& west = onyx_font::spx_font(onyx_font::spx_face::west);
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// The SPX Library's seven fonts, in the order of FONTS.SPL.
    enum class spx_face {
        stop,   ///< STOP.SFN: 5 rows, the digits, the capitals and the small letters
        defsfn, ///< DEFSFN.SFN: up to 6 rows, codes 1 to 122
        mono8,  ///< MONO8.SFN: 8 rows, codes 33 to 126
        scifi,  ///< SCIFI.SFN: 8 rows, shaded, codes 33 to 126
        west,   ///< WEST.SFN: 7 rows, codes 33 to 125
        sysf,   ///< SYSF.SFN: 6 rows, codes 33 to 125
        tiny    ///< TINY.SFN: 4 rows, codes 33 to 125
    };

    /**
     * @brief One of the SPX Library's fonts, in Code Page 437, named after its file.
     * @throws std::runtime_error for a value that names no SPX font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& spx_font(spx_face face);

    /**
     * @brief The font's .SFN file, byte for byte (STOP.SFN is 2822 bytes, WEST.SFN 8557).
     * @throws std::runtime_error for a value that names no SPX font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> spx_font_file(spx_face face);

} // namespace onyx_font
