#include <onyx_font/spx_font.hh>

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
        // In spx_face's order, as data/fonts/spx/ is embedded
        constexpr std::array<std::string_view, 7> names = {"STOP", "DEFSFN", "MONO8", "SCIFI", "WEST", "SYSF", "TINY"};

        std::size_t index_of(spx_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < names.size(), "No SPX font", static_cast<int>(face));
            return index;
        }
    }

    std::span<const std::uint8_t> spx_font_file(spx_face face) {
        return internal::embedded::spx_file(index_of(face));
    }

    const bitmap_font& spx_font(spx_face face) {
        static const std::vector<bitmap_font> fonts = [] {
            std::vector<bitmap_font> out;
            out.reserve(names.size());
            for (std::size_t i = 0; i < names.size(); ++i) {
                out.push_back(internal::game::load_spx_sfn(internal::embedded::spx_file(i), std::string(names[i])));
            }
            return out;
        }();
        return fonts[index_of(face)];
    }
} // namespace onyx_font
