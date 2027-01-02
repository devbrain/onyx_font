//
// Created by igor on 12/21/2025.
//
// Internal font loader declarations
//

#pragma once

#include <onyx_font/bitmap_font.hh>
#include <onyx_font/vector_font.hh>
#include <span>

#if defined(ONYX_FONT_HAS_LOADER_FON)
#include <libexe/resources/parsers/font_parser.hpp>
#endif

namespace onyx_font::internal {

#if defined(ONYX_FONT_HAS_LOADER_FON)
    /// Load bitmap font from Windows FNT data
    struct win_bitmap_fon_loader {
        static bitmap_font load(const libexe::font_data& fd);
    };

    /// Load vector font from Windows FNT data
    struct win_vector_fon_loader {
        static vector_font load(const libexe::font_data& fd);
    };
#endif

    /// Load vector font from BGI CHR data
    struct bgi_font_loader {
        static vector_font load(std::span<const uint8_t> data);
    };

    /// GrafX's vector fonts (.chs of type 1), read as its writexy draws them (loader/game/grafx.cc)
    struct gscharset_vector_loader {
        static vector_font load(std::span<const uint8_t> data);
        static bool sniff(std::span<const uint8_t> data) noexcept;
    };

    /// Load bitmap font from GEM font data (.gft, Genus Microprogramming)
    struct gem_font_loader {
        static bitmap_font load(std::span<const uint8_t> data);
        static bool is_gem_font(std::span<const uint8_t> data);
    };

}  // namespace onyx_font::internal
