//
// Created by igor on 02/01/2027.
//
// The built-in fonts' files, byte for byte, embedded by onyx_font_embed() (cmake/onyx_font_embed.cmake)
// from data/fonts/<collection>/ in the order src/onyx_font/CMakeLists.txt lists them: the order of
// each collection's enum. A file past a collection's last is empty.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace onyx_font::internal::embedded {
    [[nodiscard]] std::span<const std::uint8_t> xlib_file(std::size_t index);
    [[nodiscard]] std::size_t xlib_file_count() noexcept;

    [[nodiscard]] std::span<const std::uint8_t> chen_file(std::size_t index);
    [[nodiscard]] std::size_t chen_file_count() noexcept;

    [[nodiscard]] std::span<const std::uint8_t> cygraph_file(std::size_t index);
    [[nodiscard]] std::size_t cygraph_file_count() noexcept;

    [[nodiscard]] std::span<const std::uint8_t> grafx_file(std::size_t index);
    [[nodiscard]] std::size_t grafx_file_count() noexcept;

    [[nodiscard]] std::span<const std::uint8_t> spx_file(std::size_t index);
    [[nodiscard]] std::size_t spx_file_count() noexcept;

    [[nodiscard]] std::span<const std::uint8_t> pix2_file(std::size_t index);
    [[nodiscard]] std::size_t pix2_file_count() noexcept;
}
