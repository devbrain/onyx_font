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
        constexpr std::string_view esi[] = {".esi", ".sms"};
        constexpr std::string_view pr[] = {".pr", ".pri"};
        constexpr std::string_view jazz[] = {".000"};
        constexpr std::string_view jazz_c[] = {".0fn"};
        constexpr std::string_view ppp[] = {".ppp"};
        constexpr std::string_view vgs[] = {".vgs"};
        constexpr std::string_view gda[] = {".gda"};
        constexpr std::string_view chs[] = {".chs"};
        constexpr std::string_view sfn[] = {".sfn"};
    }

    std::span<const game_format> game_formats() noexcept {
        // GrafX's fonts carry a signature of 11 letters; they come first. Then WWFontEditor's
        // AutoDetectTypes order: certain signatures, then a size in the header, then
        // checks on sizes alone. Formats random data can pass stay out of detection (auto_detect).
        // Nox's short header, which the editor does not read, has only sizes to check: it comes last
        // of the detected formats. XLIB's, SPX's and Pix2's fonts, which the editor does not read
        // either, have only sizes too, and are left out of detection.
        static const std::array formats{
            game_format{"gscharset", "GrafX font", chs, true, sniff_gscharset, load_gscharset},
            game_format{"jazz_c", "JazzFntC", jazz_c, true, sniff_jazz_c, load_jazz_c},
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
            game_format{"kort", "KORTFont", fnt, true, sniff_kort, load_kort},
            game_format{"esi", "ESI Font", esi, true, sniff_esi, load_esi},
            game_format{"dot_writer", "DotWriter font", pr, true, sniff_dot_writer, load_dot_writer},
            game_format{"jazz", "JazzFnt", jazz, true, sniff_jazz, load_jazz},
            game_format{"emo", "EmoFnt (CGSP)", ppp, true, sniff_emo, load_emo},
            game_format{"dyn_sq5", "DYN SQ5", fon, true, sniff_dyn_sq5, load_dyn_sq5},
            game_format{"cent", "CentFont", fnt, true, sniff_cent, load_cent},
            game_format{"dyn_v2", "DYN v2", fnt, true, sniff_dyn_v2, load_dyn_v2},
            game_format{"dyn_v1b", "DYN v1b", f16, true, sniff_dyn_v1b, load_dyn_v1b},
            game_format{"dyn_v1a", "DYN v1a", f4, true, sniff_dyn_v1a, load_dyn_v1a},
            game_format{"mythos", "MythFont", vgs, true, sniff_mythos, load_mythos},
            game_format{"kotb", "KotBFont", fnt, true, sniff_kotb, load_kotb},
            game_format{"tran", "TranFont", gda, true, sniff_tran, load_tran},
            game_format{"ww_bitfont_nox_short", "WW BitFont (NoX, short header)", fnt, true,
                        sniff_ww_bitfont_nox_short, load_ww_bitfont_nox_short},
            game_format{"ww_v1", "WWFont v1", fnt, false, sniff_ww_v1, load_ww_v1},
            game_format{"xlib", "XLIB font", fnt, false, sniff_xlib, load_xlib},
            game_format{"spx_sfn", "SPX font", sfn, false, sniff_spx_sfn, load_spx_sfn},
            game_format{"pix2", "Pix2 font", fnt, false, sniff_pix2, load_pix2},
        };
        return formats;
    }
}
