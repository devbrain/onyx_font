//
// Created by igor on 06/12/2026.
//

#include "loader/game/formats.hh"

#include <array>

namespace onyx_font::internal::game {
    namespace {
        constexpr std::string_view fnt[] = {".fnt"};
    }

    std::span<const game_format> game_formats() noexcept {
        // WWFontEditor's AutoDetectTypes order: certain signatures, then a size in the header, then
        // checks on sizes alone. Formats random data can pass stay out of detection (auto_detect).
        static const std::array formats{
            game_format{"ww_bitfont", "WW BitFont (RA2)", fnt, true, sniff_ww_bitfont, load_ww_bitfont},
            game_format{"ww_bitfont_nox", "WW BitFont (NoX)", fnt, true, sniff_ww_bitfont_nox, load_ww_bitfont_nox},
            game_format{"ww_bitfont_unicode", "WW BitFont (Unicode)", fnt, true, sniff_ww_bitfont_unicode,
                        load_ww_bitfont_unicode},
            game_format{"ww_v4", "WWFont v4", fnt, true, sniff_ww_v4, load_ww_v4},
            game_format{"ww_v3", "WWFont v3", fnt, true, sniff_ww_v3, load_ww_v3},
            game_format{"ww_v2", "WWFont v2", fnt, true, sniff_ww_v2, load_ww_v2},
            game_format{"d2k", "IG D2K", fnt, true, sniff_d2k, load_d2k},
            game_format{"ww_v1", "WWFont v1", fnt, false, sniff_ww_v1, load_ww_v1},
        };
        return formats;
    }
}
