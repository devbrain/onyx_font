#include <onyx_font/grafx_font.hh>

#include "embedded_files.hh"
#include "loader/game/formats.hh"
#include "loader/loaders.hh"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <failsafe/enforce.hh>

namespace onyx_font {
    namespace {
        // grafx_face's count, as data/fonts/grafx/ is embedded
        constexpr std::size_t face_count = 24;

        std::size_t index_of(grafx_face face) {
            const auto index = static_cast<std::size_t>(face);
            ENFORCE(index < face_count, "No GrafX font", static_cast<int>(face));
            return index;
        }
    }

    std::span<const std::uint8_t> grafx_font_file(grafx_face face) {
        return internal::embedded::grafx_file(index_of(face));
    }

    const bitmap_font& grafx_font(grafx_face face) {
        // The bitmap fonts, littn2's place empty
        static const std::vector<std::optional<bitmap_font>> fonts = [] {
            std::vector<std::optional<bitmap_font>> out(face_count);
            for (std::size_t i = 0; i < face_count; ++i) {
                if (i != static_cast<std::size_t>(grafx_face::littn2)) {
                    out[i] = internal::game::load_gscharset(internal::embedded::grafx_file(i));
                }
            }
            return out;
        }();
        const auto& font = fonts[index_of(face)];
        ENFORCE(font.has_value(), "GrafX's LITTN2 is a vector font: grafx_vector_font() reads it");
        return *font;
    }

    const vector_font& grafx_vector_font(grafx_face face) {
        ENFORCE(face == grafx_face::littn2, "GrafX's only vector font is LITTN2, not", static_cast<int>(face));
        static const vector_font font =
            internal::gscharset_vector_loader::load(internal::embedded::grafx_file(index_of(face)));
        return font;
    }
} // namespace onyx_font
