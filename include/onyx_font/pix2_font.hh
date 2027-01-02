/**
 * @file pix2_font.hh
 * @brief The embedded font of Pix2, a VGA game library for Turbo Pascal (1997).
 *
 * Provides SMALL.FNT, the font that ships with Pix2 1.4.1's utilities, byte for byte: a
 * proportional font, most of its letters 3 pixels wide and most of its glyphs 5 rows, none
 * larger than 8 x 8, codes 1 to 127 in Code Page 437.
 *
 * A Pix2 font is Pix2's PixFont record: 127 glyphs of 8 x 8 bytes, a pixel a byte and rows
 * first; the font's width and height; each glyph's width; each glyph's height; and whether it is
 * mono, drawn in one colour, as SMALL is. A glyph uses the top left of its 8 x 8. PixWrite moves
 * the pen by the glyph's width plus 1.
 *
 * Pix2's readme says "Copyright(c)1997, Jonathan Nicolas, Ethan Brodsky, Jason Morriss, Yuri
 * Kirsanov". The font is here unmodified, with that credit. It reads with the "pix2" decoder of
 * the font_registry.
 *
 * @code{.cpp}
 * #include <onyx_font/pix2_font.hh>
 *
 * const auto& pix2 = onyx_font::pix2_font(onyx_font::pix2_face::small_font);
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// Pix2's font.
    enum class pix2_face {
        small_font ///< SMALL.FNT; small is a macro of Windows' headers
    };

    /**
     * @brief Pix2's font, named after its file.
     * @throws std::runtime_error for a value that names no Pix2 font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& pix2_font(pix2_face face);

    /**
     * @brief The font's file, byte for byte: 8385 bytes.
     * @throws std::runtime_error for a value that names no Pix2 font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> pix2_font_file(pix2_face face);

} // namespace onyx_font
