//
// Created by igor on 06/12/2026.
//
// Shared machinery of the game font loaders (ported from Nyerguds' Westwood Font Editor, WTFPL).
//
// The game formats describe each glyph as an image of palette indices with its own width,
// height and offset from the top of the cell, and the font as a cell height plus a gap
// between characters. The loaders read their files into game_glyph lists; make_font turns
// those into a bitmap_font: each glyph drawn from the cell top (its offset becomes rows of
// transparency), the gap the glyph's C-space, the baseline the font's own or, for formats
// that store none, guessed from the ink (guess_baseline).
//

#pragma once

#include <onyx_font/bitmap_font.hh>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <failsafe/exception.hh>

namespace onyx_font::internal::game {

    /// Bounds-checked little-endian reads; a read past the end throws, naming the format.
    class reader {
    public:
        reader(std::span<const std::uint8_t> data, std::string_view format) noexcept
            : m_data(data), m_format(format) {
        }

        [[nodiscard]] std::size_t size() const noexcept { return m_data.size(); }
        [[nodiscard]] std::span<const std::uint8_t> data() const noexcept { return m_data; }
        [[nodiscard]] std::string_view format() const noexcept { return m_format; }

        [[nodiscard]] std::uint8_t u8(std::size_t offset) const {
            check(offset, 1);
            return m_data[offset];
        }

        [[nodiscard]] std::uint16_t u16(std::size_t offset) const {
            check(offset, 2);
            return static_cast<std::uint16_t>(m_data[offset] | (m_data[offset + 1] << 8));
        }

        [[nodiscard]] std::uint32_t u32(std::size_t offset) const {
            check(offset, 4);
            return static_cast<std::uint32_t>(m_data[offset]) | (static_cast<std::uint32_t>(m_data[offset + 1]) << 8)
                   | (static_cast<std::uint32_t>(m_data[offset + 2]) << 16)
                   | (static_cast<std::uint32_t>(m_data[offset + 3]) << 24);
        }

        [[nodiscard]] std::span<const std::uint8_t> bytes(std::size_t offset, std::size_t count) const {
            check(offset, count);
            return m_data.subspan(offset, count);
        }

        /// Whether the 4 bytes at @p offset spell @p tag
        [[nodiscard]] bool has_tag(std::size_t offset, std::string_view tag) const noexcept;

        /// Throws "<format>: <message>" unless @p condition holds
        template<typename... Args>
        void require(bool condition, Args&&... message) const {
            if (!condition) {
                THROW_RUNTIME(m_format, ":", std::forward<Args>(message)...);
            }
        }

    private:
        void check(std::size_t offset, std::size_t count) const {
            require(offset <= m_data.size() && count <= m_data.size() - offset, "data ends at", m_data.size(),
                    "bytes, before", count, "bytes at offset", offset);
        }

        std::span<const std::uint8_t> m_data;
        std::string_view m_format;
    };

    /// A layout check run as a sniff: whether it accepts the data
    template<typename Check>
    [[nodiscard]] bool accepts(std::span<const std::uint8_t> data, Check&& check) noexcept {
        try {
            check(data);
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }

    /// One glyph: width x height palette indices, y_offset rows below the top of the cell.
    struct game_glyph {
        int width = 0;
        int height = 0;
        int y_offset = 0;
        std::vector<std::uint8_t> pixels; ///< width * height values, row by row

        /// An empty glyph of a width: nothing drawn, the pen moves by the width
        static game_glyph blank(int width) {
            game_glyph g;
            g.width = width;
            return g;
        }

        /// The glyph cut or padded on the right and at the bottom (WWFontEditor's ChangeWidth and
        /// ChangeHeight); padding takes @p fill
        [[nodiscard]] game_glyph resized(int new_width, int new_height, std::uint8_t fill) const;

        /// The row below the glyph's last ink, from the cell top; nullopt if it has none
        [[nodiscard]] std::optional<int> ink_bottom(std::uint8_t transparent) const;
    };

    /**
     * @brief Packed rows to one value per pixel (WWFontEditor's ImageUtils.ConvertTo8Bit).
     *
     * @param in The data
     * @param offset Where the rows start
     * @param width, height The image's size
     * @param bits_per_pixel 1, 2, 4 or 8
     * @param order Where pixel 0 sits in a byte: highest bits (msb_first) or lowest
     * @param stride Bytes per row; 0 for the least that holds a row
     */
    [[nodiscard]] std::vector<std::uint8_t> unpack(const reader& in, std::size_t offset, int width, int height,
                                                   int bits_per_pixel, bit_order order, std::size_t stride = 0);

    /// Bytes per row of a packed image: ceil(width * bits_per_pixel / 8)
    [[nodiscard]] constexpr std::size_t packed_row_bytes(int width, int bits_per_pixel) noexcept {
        return (static_cast<std::size_t>(width) * static_cast<std::size_t>(bits_per_pixel) + 7u) / 8u;
    }

    /// What a format says about the font as a whole.
    struct font_desc {
        std::string name;                  ///< The format's name (game fonts carry none of their own)
        std::uint8_t bits_per_pixel = 1;
        std::uint8_t transparent = 0;
        int cell_height = 0;               ///< The font's height; ink reaching lower makes the cell taller
        int gap = 0;                       ///< Pixels between characters
        int line_gap = 0;                  ///< Rows between lines
        std::optional<int> baseline;       ///< Rows from the cell top to the baseline, if the format stores it
        charset encoding = charset::latin1;
    };

    /// A font whose glyph i shows code first + i
    [[nodiscard]] bitmap_font make_font(const font_desc& desc, char32_t first, std::vector<game_glyph> glyphs);

    /// A font whose codes are given by a code map (codes sharing glyphs, gaps, codes above a byte)
    [[nodiscard]] bitmap_font make_font(const font_desc& desc, std::vector<code_glyph> codes,
                                        std::vector<game_glyph> glyphs);

    /**
     * @brief The row where most glyphs' ink ends, counted from the cell top (WWFontEditor's
     *        CalculateLineHeight); glyphs without ink do not vote, equal glyphs vote once, and
     *        ties go to the lower row.
     * @return nullopt if no glyph has ink
     */
    [[nodiscard]] std::optional<int> most_common_ink_bottom(std::span<const game_glyph> glyphs,
                                                            std::uint8_t transparent);

    /**
     * @brief The baseline of a font that stores none, counted from the cell top: the row where the
     *        ink of its digits and its lowercase letters without descenders ends, if at least five
     *        of them have ink and two-thirds of those end on one row; otherwise
     *        most_common_ink_bottom() over every glyph.
     * @param reference The indices in @p glyphs of the glyphs drawing those codes
     * @return nullopt if no glyph has ink
     */
    [[nodiscard]] std::optional<int> guess_baseline(std::span<const game_glyph> glyphs,
                                                    std::span<const std::size_t> reference,
                                                    std::uint8_t transparent);
}
