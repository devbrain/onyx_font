/**
 * @file cygraph_font.hh
 * @brief Embedded fonts of Cyest Graph, the VESA graphics unit of Prana's PC's Cyest Desk (1997).
 *
 * Provides 61 of the 64 fonts that Cyest Graph 3.2, a Turbo Pascal unit for DOS, keeps in its
 * library file CYGRAPH.CSL, byte for byte, each named after the constant Cyest Graph gives its
 * offset in the file, without "font": Dragonfont is dragon, and Smallfont small_font, as small is
 * a macro of Windows' headers. The other three, Font8X8, Font8X14 and Font8X16, are copies of
 * IBM's BIOS fonts, which onyx_font has as bios_font_8x8() and the others.
 *
 * Each font is a byte, its width; a byte, its rows; then the 256 glyphs of Code Page 437, each
 * its rows, a byte a row with the leftmost pixel in the top bit. The fonts of other scripts,
 * cyrillic, greek, hebrew and thai, draw their letters on the Latin letters' codes and keep Code
 * Page 437's upper half.
 *
 * The fonts space as Cyest Graph's OutTextXY drew them, with the separator of 0 that all of its
 * programs chose: the pen moves by the font's width, and each row draws one bit more than that,
 * up to its 8 bits. The two fonts 6 pixels wide, font8x8thin and small_font, so draw 7 columns
 * and move by 6.
 *
 * Cyest Desk's notes say "Copyright (c) 1997 Prana's PC. All right reserved." The fonts are here
 * unmodified, with that credit.
 *
 * @code{.cpp}
 * #include <onyx_font/cygraph_font.hh>
 *
 * const auto& dragon = onyx_font::cygraph_font(onyx_font::cygraph_face::dragon);
 * @endcode
 */

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>

namespace onyx_font {

    /// Cyest Graph's 61 fonts, in the order of CYGRAPH.CSL; each comment names its constant.
    enum class cygraph_face {
        alps10,             ///< Alps10Font: 8 wide, 10 rows
        georgian,           ///< Georgianfont: 8 wide, 14 rows
        alps7,              ///< Alps7Font: 8 wide, 7 rows
        alps8,              ///< Alps8Font: 8 wide, 8 rows
        alps9,              ///< Alps9Font: 8 wide, 9 rows
        antique,            ///< Antiquefont: 8 wide, 14 rows
        font36,             ///< Font36: 8 wide, 11 rows
        courier,            ///< Courierfont: 8 wide, 14 rows
        blcksnsf,           ///< Blcksnsffont: 8 wide, 10 rows
        block,              ///< Blockfont: 8 wide, 14 rows
        lcd,                ///< Lcdfont: 8 wide, 14 rows
        bold,               ///< Boldfont: 8 wide, 14 rows
        alps11,             ///< Alps11Font: 8 wide, 11 rows
        bigserif,           ///< Bigseriffont: 8 wide, 14 rows
        modern,             ///< Modernfont: 8 wide, 16 rows
        ocr,                ///< Ocrfont: 8 wide, 14 rows
        cntdown,            ///< Cntdownfont: 8 wide, 14 rows
        computer,           ///< Computerfont: 8 wide, 14 rows
        future,             ///< Futurefont: 8 wide, 14 rows
        gaelic,             ///< Gaelicfont: 8 wide, 14 rows
        font44,             ///< Font44: 8 wide, 9 rows
        font8x10,           ///< Font8X10: 8 wide, 10 rows
        alps,               ///< Alpsfont: 8 wide, 14 rows
        cyrillic,           ///< Cyrillicfont: 8 wide, 14 rows
        alps6,              ///< Alps6Font: 8 wide, 6 rows
        scribble,           ///< Scribblefont: 8 wide, 16 rows
        script,             ///< Scriptfont: 8 wide, 14 rows
        script2,            ///< Script2Font: 8 wide, 14 rows
        dragon,             ///< Dragonfont: 8 wide, 16 rows
        font30,             ///< Font30: 8 wide, 13 rows
        side,               ///< Sidefont: 8 wide, 10 rows
        font3q,             ///< Font3Q: 8 wide, 12 rows
        similite,           ///< Similitefont: 8 wide, 14 rows
        italic,             ///< Italicfont: 8 wide, 14 rows
        font8x11sns,        ///< Font8X11Sns: 8 wide, 11 rows
        sanserif,           ///< Sanseriffont: 8 wide, 14 rows
        medieval,           ///< Medievalfont: 8 wide, 14 rows
        font8x8thin,        ///< Font8X8Thin: 6 wide, 8 rows, 7 columns drawn
        hollow,             ///< Hollowfont: 8 wide, 14 rows
        frankfrt,           ///< Frankfrtfont: 8 wide, 14 rows
        fresno,             ///< Fresnofont: 8 wide, 14 rows
        oldeng,             ///< Oldengfont: 8 wide, 14 rows
        broadway,           ///< Broadwayfont: 8 wide, 14 rows
        hebrew,             ///< Hebrewfont: 8 wide, 14 rows
        italics,            ///< Italicsfont: 8 wide, 14 rows
        itt,                ///< Ittfont: 8 wide, 14 rows
        super,              ///< Superfont: 8 wide, 8 rows
        greek,              ///< Greekfont: 8 wide, 14 rows
        roman,              ///< Romanfont: 8 wide, 14 rows
        thai,               ///< Thaifont: 8 wide, 14 rows
        thin,               ///< Thinfont: 8 wide, 14 rows
        huge,               ///< Hugefont: 8 wide, 16 rows
        hylas,              ///< Hylasfont: 8 wide, 14 rows
        ocr2,               ///< Ocr2Font: 8 wide, 14 rows
        small_font,         ///< Smallfont: 6 wide, 6 rows, 7 columns drawn
        font8x14thi,        ///< Font8X14Thi: 8 wide, 14 rows
        smalcaps,           ///< Smalcapsfont: 8 wide, 14 rows
        stretch,            ///< Stretchfont: 8 wide, 14 rows
        senapl,             ///< Senaplfont: 8 wide, 14 rows
        deco,               ///< Decofont: 8 wide, 16 rows
        hearst              ///< Hearstfont: 8 wide, 16 rows
    };

    /**
     * @brief One of Cyest Graph's fonts, in Code Page 437, named after its constant.
     * @throws std::runtime_error for a value that names no Cyest Graph font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT const bitmap_font& cygraph_font(cygraph_face face);

    /**
     * @brief The font's bytes in CYGRAPH.CSL, byte for byte (3586 for a font of 14 rows).
     * @throws std::runtime_error for a value that names no Cyest Graph font.
     */
    [[nodiscard]] ONYX_FONT_EXPORT std::span<const std::uint8_t> cygraph_font_file(cygraph_face face);

} // namespace onyx_font
