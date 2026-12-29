/**
 * @file bios_font.hh
 * @brief Embedded IBM BIOS fonts (CP437).
 *
 * Provides built-in bitmap fonts with the glyphs of IBM's video ROM
 * fonts, covering all 256 code points of Code Page 437:
 *
 * - **8x8** — the IBM PC BIOS font, which the EGA and VGA carry too (2048 bytes)
 * - **8x14** — the EGA's text mode font, which the VGA carries too (3584 bytes)
 * - **8x16** — the VGA's text mode font (4096 bytes)
 *
 * The glyphs are IBM's, as VileR's Ultimate Oldschool PC Font Pack
 * (https://int10h.org/oldschool-pc-fonts/) gives them in Bm437_IBM_BIOS,
 * Bm437_IBM_EGA_8x14 and Bm437_IBM_VGA_8x16.
 *
 * @code{.cpp}
 * #include <onyx_font/bios_font.hh>
 *
 * const auto& small = onyx_font::bios_font_8x8();
 * const auto& medium = onyx_font::bios_font_8x14();
 * const auto& large = onyx_font::bios_font_8x16();
 * @endcode
 *
 * Each font's ROM table is there too, as the BIOS hands it to a program (int 10h, function
 * 1130h): 256 glyphs in CP437 order, a byte a row with the leftmost pixel in bit 7, so row y of
 * glyph c is byte c * rows + y.
 *
 * @code{.cpp}
 * const std::span<const std::uint8_t> rom = onyx_font::bios_font_8x16_rows();
 * const bool lit = (rom['A' * 16 + 5] & (0x80u >> 3)) != 0;  // pixel (3, 5) of 'A'
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /**
     * @brief Get the embedded IBM PC BIOS 8x8 bitmap font.
     *
     * Compact font suitable for small displays and dense text.
     * 256 glyphs, 8 bytes per glyph, 2048 bytes total.
     *
     * @return Const reference to the 8x8 bitmap font
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& bios_font_8x8();

    /**
     * @brief The 8x8 font's ROM table: 256 glyphs of 8 rows, 2048 bytes.
     *
     * Row y of glyph c is byte c * 8 + y, its leftmost pixel in bit 7.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> bios_font_8x8_rows();

    /**
     * @brief Get the embedded EGA 8x14 bitmap font.
     *
     * Medium-height font from the EGA text mode.
     * 256 glyphs, 14 bytes per glyph, 3584 bytes total.
     *
     * @return Const reference to the EGA 8x14 bitmap font
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& bios_font_8x14();

    /**
     * @brief The EGA 8x14 font's ROM table: 256 glyphs of 14 rows, 3584 bytes.
     *
     * Row y of glyph c is byte c * 14 + y, its leftmost pixel in bit 7.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> bios_font_8x14_rows();

    /**
     * @brief Get the embedded VGA 8x16 bitmap font.
     *
     * Standard VGA text mode font, the most commonly used size.
     * 256 glyphs, 16 bytes per glyph, 4096 bytes total.
     *
     * @return Const reference to the VGA 8x16 bitmap font
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& bios_font_8x16();

    /**
     * @brief The VGA 8x16 font's ROM table: 256 glyphs of 16 rows, 4096 bytes.
     *
     * Row y of glyph c is byte c * 16 + y, its leftmost pixel in bit 7.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> bios_font_8x16_rows();

} // namespace onyx_font
