//
// Created by igor on 06/12/2026.
//

#include "loader/game/formats.hh"

#include <array>

namespace onyx_font::internal::game {
    namespace {
        constexpr std::string_view fnt[] = {".fnt"};
        constexpr std::string_view fon[] = {".fon"};
        constexpr std::string_view f4[] = {".f4"};
        constexpr std::string_view f16[] = {".f16", ".dat"};
    }

    std::span<const game_format> game_formats() noexcept {
        // WWFontEditor's AutoDetectTypes order: certain signatures, then a size in the header, then
        // checks on sizes alone. Formats random data can pass stay out of detection (auto_detect).
        static const std::array formats{
            game_format{"dyn_v3", "DYN v3", fnt, true, sniff_dyn_v3, load_dyn_v3},
            game_format{"dyn_v4", "DYN v4", fnt, true, sniff_dyn_v4, load_dyn_v4},
            game_format{"dyn_v5", "DYN v5", fnt, true, sniff_dyn_v5, load_dyn_v5},
            game_format{"dyn_v6", "DYN v6", fon, true, sniff_dyn_v6, load_dyn_v6},
            game_format{"ww_bitfont", "WW BitFont (RA2)", fnt, true, sniff_ww_bitfont, load_ww_bitfont},
            game_format{"ww_bitfont_nox", "WW BitFont (NoX)", fnt, true, sniff_ww_bitfont_nox, load_ww_bitfont_nox},
            game_format{"ww_bitfont_unicode", "WW BitFont (Unicode)", fnt, true, sniff_ww_bitfont_unicode,
                        load_ww_bitfont_unicode},
            game_format{"ww_v4", "WWFont v4", fnt, true, sniff_ww_v4, load_ww_v4},
            game_format{"ww_v3", "WWFont v3", fnt, true, sniff_ww_v3, load_ww_v3},
            game_format{"ww_v2", "WWFont v2", fnt, true, sniff_ww_v2, load_ww_v2},
            game_format{"d2k", "IG D2K", fnt, true, sniff_d2k, load_d2k},
            game_format{"dyn_sq5", "DYN SQ5", fon, true, sniff_dyn_sq5, load_dyn_sq5},
            game_format{"dyn_v2", "DYN v2", fnt, true, sniff_dyn_v2, load_dyn_v2},
            game_format{"dyn_v1b", "DYN v1b", f16, true, sniff_dyn_v1b, load_dyn_v1b},
            game_format{"dyn_v1a", "DYN v1a", f4, true, sniff_dyn_v1a, load_dyn_v1a},
            game_format{"ww_v1", "WWFont v1", fnt, false, sniff_ww_v1, load_ww_v1},
        };
        return formats;
    }
}
