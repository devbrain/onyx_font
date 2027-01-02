/**
 * @file xlib_font.hh
 * @brief Embedded XLIB fonts: small hand-tuned faces of a DOS Mode X library.
 *
 * Provides the nine fonts that ship with XLIB, Themie Gouthas' Mode X graphics library for DOS
 * (1992-1993, with code by Matthew MacKenzie), in Tristan Tarrant's conversion for Borland and
 * Turbo Pascal, byte for byte as its .FNT files hold them:
 *
 * - **TINY4** — proportional, 4 rows
 * - **SMALTHIN** — proportional, 6 rows
 * - **FIXED6X8** — fixed, 6 pixels wide, 8 rows
 * - **VAR6X8** — proportional, 8 rows
 * - **CRISP6X9** — proportional, 9 rows
 * - **VARSWISL** and **VARSWISB** — proportional, light and bold, 9 rows
 * - **MODERNB** — proportional, bold, 10 rows
 * - **TIMPANI** — proportional, 11 rows
 *
 * FIXED6X8 covers codes 30 to 127, VAR6X8 30 to 126 and the others 32 to 127, in Code Page 437:
 * 30 and 31 are its arrows, and FIXED6X8's 127 its house. The others leave 127 blank, MODERNB and
 * TIMPANI 126 (~) too, and TINY4 95 (_). XLIB.DOC places the library "in the public domain" and
 * asks that it stay there and that no "modified or incomplete versions of this library" be
 * distributed; its author informally reserves "all rights to the code in XLIB". The fonts are
 * here unmodified, with that credit.
 *
 * @code{.cpp}
 * #include <onyx_font/xlib_font.hh>
 *
 * const auto& tiny = onyx_font::xlib_font(onyx_font::xlib_face::tiny4);
 * const auto& tall = onyx_font::xlib_font(onyx_font::xlib_face::timpani);
 * @endcode
 *
 * Each font's file is there too, as XLIB's XRegisterUserFont takes it: a word, the first code in
 * its low byte; a byte, the rows; a byte, the width, 0 for a proportional font; then each glyph's
 * rows, a byte a row with the leftmost pixel in bit 0, followed in a proportional font by its
 * width. The fonts read from these with the "xlib" decoder of the font_registry.
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// XLIB's nine fonts.
    enum class xlib_face {
        tiny4,    ///< TINY4: proportional, 4 rows, codes 32 to 127, _ and 127 blank
        smalthin, ///< SMALTHIN: proportional, 6 rows, codes 32 to 127, 127 blank
        fixed6x8, ///< FIXED6X8: 6 wide, 8 rows, codes 30 to 127; its 127 inks 7 columns, as XLIB drew it
        var6x8,   ///< VAR6X8: proportional, 8 rows, codes 30 to 126
        crisp6x9, ///< CRISP6X9: proportional, 9 rows, codes 32 to 127, 127 blank
        varswisl, ///< VARSWISL: proportional, light, 9 rows, codes 32 to 127, 127 blank
        varswisb, ///< VARSWISB: proportional, bold, 9 rows, codes 32 to 127, 127 blank
        modernb,  ///< MODERNB: proportional, bold, 10 rows, codes 32 to 127, 126 and 127 blank
        timpani   ///< TIMPANI: proportional, 11 rows, codes 32 to 127, 126 and 127 blank
    };

    /**
     * @brief One of XLIB's fonts, read from its file by the "xlib" decoder and named after it.
     * @throws std::runtime_error for a value that names no XLIB font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font(xlib_face face);

    /**
     * @brief The font's .FNT file, byte for byte (TINY4.FNT is 484 bytes, TIMPANI.FNT 1156).
     * @throws std::runtime_error for a value that names no XLIB font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_file(xlib_face face);

} // namespace onyx_font
