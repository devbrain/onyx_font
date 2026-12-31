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
 * const auto& tiny = onyx_font::xlib_font_tiny4();
 * const auto& serif = onyx_font::xlib_font_timpani();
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

    /// @brief XLIB's TINY4: proportional, 4 rows, codes 32 to 127, _ and 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_tiny4();
    /// @brief TINY4.FNT, 484 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_tiny4_file();

    /// @brief XLIB's SMALTHIN: proportional, 6 rows, codes 32 to 127, 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_smalthin();
    /// @brief SMALTHIN.FNT, 676 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_smalthin_file();

    /// @brief XLIB's FIXED6X8: 6 pixels wide, 8 rows, codes 30 to 127; its 127 is 7 pixels
    ///        wide, as XLIB drew it, into the next character's first column.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_fixed6x8();
    /// @brief FIXED6X8.FNT, 788 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_fixed6x8_file();

    /// @brief XLIB's VAR6X8: proportional, 8 rows, codes 30 to 126.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_var6x8();
    /// @brief VAR6X8.FNT, 877 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_var6x8_file();

    /// @brief XLIB's CRISP6X9: proportional, 9 rows, codes 32 to 127, 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_crisp6x9();
    /// @brief CRISP6X9.FNT, 964 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_crisp6x9_file();

    /// @brief XLIB's VARSWISL: proportional, light, 9 rows, codes 32 to 127, 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_varswisl();
    /// @brief VARSWISL.FNT, 964 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_varswisl_file();

    /// @brief XLIB's VARSWISB: proportional, bold, 9 rows, codes 32 to 127, 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_varswisb();
    /// @brief VARSWISB.FNT, 964 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_varswisb_file();

    /// @brief XLIB's MODERNB: proportional, bold, 10 rows, codes 32 to 127, 126 and 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_modernb();
    /// @brief MODERNB.FNT, 1060 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_modernb_file();

    /// @brief XLIB's TIMPANI: proportional, 11 rows, codes 32 to 127, 126 and 127 blank.
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& xlib_font_timpani();
    /// @brief TIMPANI.FNT, 1156 bytes.
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> xlib_font_timpani_file();

} // namespace onyx_font
