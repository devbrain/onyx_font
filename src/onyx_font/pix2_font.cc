#include <onyx_font/pix2_font.hh>

#include "embedded_files.hh"
#include "loader/game/formats.hh"

#include <cstddef>
#include <cstdint>
#include <span>

#include <failsafe/enforce.hh>

namespace onyx_font {
    namespace {
        std::size_t index_of(pix2_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < 1, "No Pix2 font", static_cast<int>(face));
            return index;
        }
    }

    std::span<const std::uint8_t> pix2_font_file(pix2_face face) {
        return internal::embedded::pix2_file(index_of(face));
    }

    const bitmap_font& pix2_font(pix2_face face) {
        (void)index_of(face);
        static const bitmap_font font = internal::game::load_pix2(internal::embedded::pix2_file(0), "SMALL");
        return font;
    }
} // namespace onyx_font
