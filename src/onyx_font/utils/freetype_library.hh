//
// Created by igor on 30/12/2025.
//
// Shared FreeType library singleton with RAII cleanup.
//

#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_FONT_FORMATS_H
#include FT_TRUETYPE_TABLES_H

#include <cmath>
#include <cstring>

namespace onyx_font::detail {

    /**
     * @brief RAII singleton for FreeType library instance.
     *
     * Ensures FreeType is initialized on first use and properly
     * cleaned up at program exit. Thread-safe via C++11 static
     * initialization guarantees.
     */
    class freetype_library {
    public:
        /**
         * @brief Get the shared FreeType library instance.
         * @return FreeType library handle, or nullptr on init failure
         */
        static FT_Library get() {
            static freetype_library instance;
            return instance.m_library;
        }

    private:
        freetype_library() {
            FT_Init_FreeType(&m_library);
        }

        ~freetype_library() {
            if (m_library) {
                FT_Done_FreeType(m_library);
            }
        }

        freetype_library(const freetype_library&) = delete;
        freetype_library& operator=(const freetype_library&) = delete;

        FT_Library m_library = nullptr;
    };

    /**
     * @brief The glyph index of a code point. In a symbol font (its charmap Microsoft Symbol) a code point
     * below U+0100 is looked for at U+F000 plus it too, as Windows maps a symbol font's 8-bit codes:
     * Marlett's 'r' is U+F072.
     */
    inline FT_UInt char_index(FT_Face face, FT_ULong codepoint) {
        const FT_UInt index = FT_Get_Char_Index(face, codepoint);
        if (index == 0 && codepoint < 0x100 && face->charmap != nullptr &&
            face->charmap->encoding == FT_ENCODING_MS_SYMBOL) {
            return FT_Get_Char_Index(face, 0xF000 + codepoint);
        }
        return index;
    }

    /**
     * @brief Whether a TrueType face asks to be scaled to whole pixels per em (its head table's flags, bit 3).
     *
     * FreeType's TrueType driver honours the request only for hinted glyphs, internally: the face's public size
     * metrics keep the fractional scale. Nearly all TrueType fonts set the bit (Arial, Marlett).
     */
    inline bool wants_whole_pixels_per_em(FT_Face face) {
        const char* format = FT_Get_Font_Format(face);
        if (!format || std::strcmp(format, "TrueType") != 0) {
            return false;
        }
        const auto* head = static_cast<const TT_Header*>(FT_Get_Sfnt_Table(face, FT_SFNT_HEAD));
        return head && (head->Flags & 8) != 0;
    }

    /**
     * @brief Scale @p face to @p pixel_height pixels per em.
     *
     * Every size query and every rendered glyph goes through this, so all see one scale: fractional, or
     * rounded to whole pixels per em for a face that asks for it (wants_whole_pixels_per_em), as its hinted
     * glyphs are drawn either way.
     *
     * @return false for a size that is not positive, or one FreeType refuses.
     */
    inline bool set_pixel_size(FT_Face face, float pixel_height) {
        if (!face || !(pixel_height > 0.0f)) {
            return false;
        }
        // FT_F26Dot6 is FreeType's `signed long`, what lround returns
        FT_F26Dot6 char_size = std::lround(static_cast<double>(pixel_height) * 64.0);
        if (wants_whole_pixels_per_em(face)) {
            char_size = (char_size + 32) & ~FT_F26Dot6{63}; // FreeType's own rounding of a ppem
        }
        return char_size > 0 && FT_Set_Char_Size(face, 0, char_size, 72, 72) == 0;
    }

    /// The axis a value in font units lies on, for scaled()
    enum class axis { x, y };

    /// @brief @p units font units in pixels at the size set_pixel_size() last gave @p face.
    inline float scaled(FT_Face face, FT_Long units, axis along) {
        const FT_Fixed scale = along == axis::x ? face->size->metrics.x_scale : face->size->metrics.y_scale;
        // scale is 16.16 from font units to 26.6 pixels
        return static_cast<float>(static_cast<double>(units) * static_cast<double>(scale) / (65536.0 * 64.0));
    }

} // namespace onyx_font::detail
