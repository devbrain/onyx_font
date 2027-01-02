/**
 * @file grafx_font.hh
 * @brief Embedded fonts of GrafX, Stefan Goehler's VESA graphics unit for Turbo Pascal (1996-1998).
 *
 * Provides the 24 fonts that ship with GrafX 1.4 in its FONTS directory, byte for byte as its .CHS
 * files hold them, each named after its file: DRAGON.CHS is dragon, NEW.CHS new_font. The three
 * others there, SYS8X16, SYS16X16 and SYSFONT2, are copies of IBM's BIOS fonts, which onyx_font
 * has as bios_font_8x16() and the others.
 *
 * - 22 bitmap fonts, 8 pixels wide and 16 rows, in Code Page 437: the pen moves by 9.
 * - **hyena**: 8-bit glyphs up to 32 rows, codes 32 to 253. Its pixels are palette indices, 0
 *   transparent and 32 to 63 a ramp of grey: GrafX's demo, in a line left commented out, gives
 *   index 32 + i the grey 2i + 1 of 63, i from 0 to 31. HYENA's header gives fewer bytes than its
 *   glyphs take, so GrafX drew its ß, °, ⁿ and ² from memory it had not read; they come here from
 *   the file.
 * - **littn2**: GrafX's vector font, "Small Font", codes 33 to 255 and a space. Its points are
 *   pixels at its native size, 28 rows: there a capital is 18 pixels tall. GrafX kept 16
 *   points a glyph and drew the rest of &, ▒, ▓ and Φ from the next glyph's; they come here whole,
 *   from the file.
 *
 * The fonts space as GrafX's writexy drew them: a bitmap font moves the pen by its width and the
 * distance its header gives, 1; HYENA by each glyph's width less one and its distance, 2, and by
 * 5 for a space or a glyph 1 pixel wide; LITTN2 by the widest of a glyph's points after its first,
 * plus 6, and by 17 for a space. LITTN2's baseline is the lowest point of its T, the text height
 * GrafX gives.
 *
 * GRAFX.TXT says "(c) 1996-1998 by Stefan Goehler, Germany", and calls the unit freeware but for
 * commercial use. The fonts are here unmodified, with that credit. They read with the "gscharset"
 * decoders of the font_registry, a bitmap one for the 23 bitmap fonts and a vector one for LITTN2.
 *
 * @code{.cpp}
 * #include <onyx_font/grafx_font.hh>
 *
 * const auto& dragon = onyx_font::grafx_font(onyx_font::grafx_face::dragon);
 * const auto& vector = onyx_font::grafx_vector_font(onyx_font::grafx_face::littn2);
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>
#include <onyx_font/vector_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// GrafX's 24 fonts, by file name.
    enum class grafx_face {
        antique,  ///< ANTIQUE.CHS
        atrax,    ///< ATRAX.CHS
        bold,     ///< BOLD.CHS
        broadway, ///< BROADWAY.CHS
        computer, ///< COMPUTER.CHS
        courier,  ///< COURIER.CHS
        descent,  ///< DESCENT.CHS
        dragon,   ///< DRAGON.CHS
        frankfrt, ///< FRANKFRT.CHS
        future,   ///< FUTURE.CHS
        hollow,   ///< HOLLOW.CHS
        hyena,    ///< HYENA.CHS: 8-bit, grey levels
        italic,   ///< ITALIC.CHS
        lcd,      ///< LCD.CHS
        lite,     ///< LITE.CHS
        littn2,   ///< LITTN2.CHS: the vector font
        medieval, ///< MEDIEVAL.CHS
        new_font, ///< NEW.CHS
        ocr,      ///< OCR.CHS
        roman,    ///< ROMAN.CHS
        sans,     ///< SANS.CHS
        scribble, ///< SCRIBBLE.CHS
        script,   ///< SCRIPT.CHS
        stakka    ///< STAKKA.CHS
    };

    /**
     * @brief One of GrafX's bitmap fonts, named as its header names it ("dragon", "Hyena").
     * @throws std::runtime_error for littn2, a vector font, or a value that names no GrafX font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& grafx_font(grafx_face face);

    /**
     * @brief GrafX's vector font, "Small Font".
     * @throws std::runtime_error for any value but littn2.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const vector_font& grafx_vector_font(grafx_face face);

    /**
     * @brief The font's .CHS file, byte for byte (DRAGON.CHS is 4160 bytes, LITTN2.CHS 7023).
     * @throws std::runtime_error for a value that names no GrafX font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> grafx_font_file(grafx_face face);

} // namespace onyx_font
