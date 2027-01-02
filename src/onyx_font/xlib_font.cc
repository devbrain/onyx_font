#include <onyx_font/xlib_font.hh>

#include "embedded_files.hh"
#include "loader/game/formats.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <failsafe/enforce.hh>

namespace onyx_font {
    namespace {
        // In xlib_face's order, as data/fonts/xlib/ is embedded
        constexpr std::array<std::string_view, 9> names = {
            "TINY4", "SMALTHIN", "FIXED6X8", "VAR6X8", "CRISP6X9", "VARSWISL", "VARSWISB", "MODERNB", "TIMPANI",
        };

        std::size_t index_of(xlib_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < names.size(), "No XLIB font", static_cast<int>(face));
            return index;
        }
    }

    std::span<const std::uint8_t> xlib_font_file(xlib_face face) {
        return internal::embedded::xlib_file(index_of(face));
    }

    const bitmap_font& xlib_font(xlib_face face) {
        static const std::vector<bitmap_font> fonts = [] {
            std::vector<bitmap_font> out;
            out.reserve(names.size());
            for (std::size_t i = 0; i < names.size(); ++i) {
                out.push_back(internal::game::load_xlib(internal::embedded::xlib_file(i), std::string(names[i])));
            }
            return out;
        }();
        return fonts[index_of(face)];
    }
} // namespace onyx_font
