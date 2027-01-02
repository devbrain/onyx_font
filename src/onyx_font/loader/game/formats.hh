//
// Created by igor on 06/12/2026.
//
// The game font formats (ported from Nyerguds' Westwood Font Editor 1.15, WTFPL).
//

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace onyx_font::internal::game {

    /// One game font format, as font_registry offers it.
    struct game_format {
        std::string_view name;                          ///< Decoder name ("ww_v3")
        std::string_view title;                         ///< The fonts' name (WWFontEditor's type name)
        std::span<const std::string_view> extensions;   ///< Lowercase, with the dot
        bool auto_detect;                               ///< false: recognised by sizes random data can match
        bool (*sniff)(std::span<const std::uint8_t> data) noexcept;
        bitmap_font (*load)(std::span<const std::uint8_t> data);
    };

    /// Every game format, in WWFontEditor's detection order: signatures first, size checks last.
    [[nodiscard]] std::span<const game_format> game_formats() noexcept;

    // Westwood Studios (westwood.cc)
    bool sniff_ww_v1(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_v1(std::span<const std::uint8_t> data);
    bool sniff_ww_v2(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_v2(std::span<const std::uint8_t> data);
    bool sniff_ww_v3(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_v3(std::span<const std::uint8_t> data);
    bool sniff_ww_v4(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_v4(std::span<const std::uint8_t> data);
    bool sniff_ww_bitfont(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_bitfont(std::span<const std::uint8_t> data);
    bool sniff_ww_bitfont_nox(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_bitfont_nox(std::span<const std::uint8_t> data);
    bool sniff_ww_bitfont_nox_short(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_bitfont_nox_short(std::span<const std::uint8_t> data);
    bool sniff_ww_bitfont_unicode(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_ww_bitfont_unicode(std::span<const std::uint8_t> data);
    bool sniff_d2k(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_d2k(std::span<const std::uint8_t> data);

    // Dynamix (dynamix.cc)
    bool sniff_dyn_v1a(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v1a(std::span<const std::uint8_t> data);
    bool sniff_dyn_v1b(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v1b(std::span<const std::uint8_t> data);
    bool sniff_dyn_v2(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v2(std::span<const std::uint8_t> data);
    bool sniff_dyn_v3(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v3(std::span<const std::uint8_t> data);
    bool sniff_dyn_v4(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v4(std::span<const std::uint8_t> data);
    bool sniff_dyn_v5(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v5(std::span<const std::uint8_t> data);
    bool sniff_dyn_v6(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_v6(std::span<const std::uint8_t> data);
    bool sniff_dyn_sq5(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dyn_sq5(std::span<const std::uint8_t> data);

    // Jazz Jackrabbit (jazz.cc)
    bool sniff_jazz(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_jazz(std::span<const std::uint8_t> data);
    bool sniff_jazz_c(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_jazz_c(std::span<const std::uint8_t> data);

    // Single games and tools (misc.cc)
    bool sniff_kort(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_kort(std::span<const std::uint8_t> data);
    bool sniff_esi(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_esi(std::span<const std::uint8_t> data);
    bool sniff_dot_writer(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_dot_writer(std::span<const std::uint8_t> data);
    bool sniff_cent(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_cent(std::span<const std::uint8_t> data);
    bool sniff_emo(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_emo(std::span<const std::uint8_t> data);
    bool sniff_mythos(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_mythos(std::span<const std::uint8_t> data);
    bool sniff_kotb(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_kotb(std::span<const std::uint8_t> data);
    bool sniff_tran(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_tran(std::span<const std::uint8_t> data);

    // GrafX, a VESA graphics unit for Turbo Pascal (grafx.cc): its bitmap fonts, 1-bit and 8-bit
    bool sniff_gscharset(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_gscharset(std::span<const std::uint8_t> data);

    // The SPX Library, a VGA game library for Turbo Pascal (spx.cc)
    bool sniff_spx_sfn(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_spx_sfn(std::span<const std::uint8_t> data);
    /// An SPX font named @p name, as the built-in ones are
    bitmap_font load_spx_sfn(std::span<const std::uint8_t> data, std::string name);

    // Pix2, a VGA game library for Turbo Pascal (spx.cc)
    bool sniff_pix2(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_pix2(std::span<const std::uint8_t> data);
    /// A Pix2 font named @p name, as the built-in one is
    bitmap_font load_pix2(std::span<const std::uint8_t> data, std::string name);

    // XLIB, a Mode X library for DOS (xlib.cc)
    bool sniff_xlib(std::span<const std::uint8_t> data) noexcept;
    bitmap_font load_xlib(std::span<const std::uint8_t> data);
    /// An XLIB font named @p name, as the built-in ones are
    bitmap_font load_xlib(std::span<const std::uint8_t> data, std::string name);
}
