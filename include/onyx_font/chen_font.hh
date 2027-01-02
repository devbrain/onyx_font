/**
 * @file chen_font.hh
 * @brief Embedded fonts of Jou-Nan Chen's VGA and SuperVGA programs for DOS (1994).
 *
 * Provides the 34 fonts that ship with Jou-Nan Chen's Turbo Pascal programs and units
 * (National Chung-Hsing University, Taiwan), byte for byte as his .FNT files hold them, named by
 * their style and their size as the file names give them: 1616GTH#.FNT is gothic_16x16.
 *
 * The files have no header. Each glyph is its rows, top first, a row taking as many whole bytes
 * as the width needs, with the leftmost pixel in the top bit; the 9-pixel fonts keep 8 bits a
 * row. Most fonts hold the 96 codes from 32, three the 256 codes of Code Page 437 and four only
 * the digits and the capitals, 0 to 9 then A to Z. 1616CHN holds 45 Chinese characters, Chen's
 * name 陳洲男 among them, on the codes 97 to 141 that his font viewer gave them, with no code
 * points of their own: five of them repeat others smaller.
 *
 * The fonts space as his units drew them. A fixed font moves the pen by its width, the 9-pixel
 * fonts' 9th column staying empty. A proportional font, a # in its file name, moves the pen by
 * its ink's rightmost column plus 2, and a glyph without ink by half its width rounded up to a
 * byte. The fonts without a space get a blank one as wide as the font: his units moved the pen
 * by that much for a code past a font's glyphs.
 *
 * Chen's notes say: "VGA/SuperVGA/Text/Graphics Programs and Data, Copyright (C) 1994 by Jou-Nan
 * Chen", and ask that the copyright of his data be written where it is used. The fonts are
 * here unmodified, with that credit.
 *
 * @code{.cpp}
 * #include <onyx_font/chen_font.hh>
 *
 * const auto& gothic = onyx_font::chen_font(onyx_font::chen_face::gothic_16x16);
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// Jou-Nan Chen's 34 fonts, by style and size; each comment names its file.
    enum class chen_face {
        small_6x6,      ///< 0606.FNT: fixed, codes 32 to 127
        small_6x8,      ///< 0608.FNT: fixed, codes 32 to 127
        art_8x8,        ///< 0808ART.FNT: fixed, codes 32 to 127
        computer_8x8,   ///< 0808COM.FNT: fixed, codes 32 to 127
        old_8x8,        ///< 0808OLD.FNT: fixed, codes 32 to 127
        thin_8x8,       ///< 0808ONE#.FNT: proportional, one-pixel strokes, codes 32 to 127
        simple_8x8,     ///< 0808SIM#.FNT: proportional, codes 32 to 127
        space_8x8,      ///< 0808SPC.FNT: fixed, codes 32 to 127
        space2_8x8,     ///< 0808SPC2.FNT: fixed, codes 32 to 127
        thin_8x12,      ///< 0812ONE.FNT: fixed, one-pixel strokes, codes 32 to 127
        thin_8x14,      ///< 0814ONE.FNT: fixed, one-pixel strokes, codes 32 to 127
        system_9x12,    ///< 0912SYS.FNT: fixed, Code Page 437's 256 codes
        computer_9x16,  ///< 0916COM.FNT: fixed, codes 32 to 127
        courier_9x16,   ///< 0916COUR.FNT: fixed, codes 32 to 127
        old_9x16,       ///< 0916OLD.FNT: fixed, codes 32 to 127
        roman_9x16,     ///< 0916ROM.FNT: fixed, Code Page 437's 256 codes
        system_9x16,    ///< 0916SYS.FNT: fixed, Code Page 437's 256 codes
        simple_12x12,   ///< 1212SIM#.FNT: proportional, codes 32 to 127
        roman_12x16,    ///< 1216ROM#.FNT: proportional, codes 32 to 127
        bold_16x16,     ///< 1616BLD#.FNT: proportional, codes 32 to 127
        chinese_16x16,  ///< 1616CHN.FNT: fixed, 45 Chinese characters on codes 97 to 141, and a space
        computer_16x16, ///< 1616COM.FNT: fixed, codes 32 to 127
        cut_16x16,      ///< 1616CUT.FNT: fixed, codes 32 to 127
        gothic_16x16,   ///< 1616GTH#.FNT: proportional, codes 32 to 127
        hand_16x16,     ///< 1616HND.FNT: fixed, codes 32 to 127
        lcd_16x16,      ///< 1616LCD.FNT: fixed, the digits, the capitals and a space
        old_16x16,      ///< 1616OLD.FNT: fixed, codes 32 to 127
        roman_16x16,    ///< 1616ROM#.FNT: proportional, codes 32 to 127
        simple_16x16,   ///< 1616SIM#.FNT: proportional, codes 32 to 127
        space_16x16,    ///< 1616SPC.FNT: fixed, codes 32 to 127
        space2_16x16,   ///< 1616SPC2.FNT: fixed, codes 32 to 127
        bold_24x24,     ///< 2424BLD.FNT: fixed, the digits, the capitals and a space
        roman_24x24,    ///< 2424ROM.FNT: fixed, the digits, the capitals and a space
        round_24x24     ///< 2424ROUD.FNT: fixed, the digits, the capitals and a space
    };

    /**
     * @brief One of Chen's fonts, in Code Page 437, named after its file.
     * @throws std::runtime_error for a value that names no Chen font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& chen_font(chen_face face);

    /**
     * @brief The font's .FNT file, byte for byte (0606.FNT is 576 bytes, 2424ROUD.FNT 2592).
     * @throws std::runtime_error for a value that names no Chen font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> chen_font_file(chen_face face);

} // namespace onyx_font
