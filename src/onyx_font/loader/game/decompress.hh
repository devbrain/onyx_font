//
// Created by igor on 06/12/2026.
//
// The compression schemes of the game font formats (ported from Nyerguds' Westwood Font Editor
// 1.15, WTFPL). Each unpacks exactly the size its format names (PPP: up to a limit): data that
// ends first, or codes that make no sense, throw.
//

#pragma once

#include "loader/game/game_font.hh"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace onyx_font::internal::game {

    /**
     * @brief Dynamix RLE (DynamixCompression.RleDecode): a byte n below 0x80 copies the n bytes
     *        after it, n from 0x80 repeats the byte after it n & 0x7F times.
     * @param packed The packed bytes
     * @param size The unpacked size
     */
    [[nodiscard]] std::vector<std::uint8_t> dynamix_rle_decode(const reader& packed, std::size_t size);

    /**
     * @brief Dynamix LZW (DynamixLzwDecoder): codes of 9 to 12 bits, lowest bit first; 0x100 resets
     *        the dictionary and skips the rest of the block of 8 codes it ends.
     * @param packed The packed bytes
     * @param size The unpacked size
     */
    [[nodiscard]] std::vector<std::uint8_t> dynamix_lzw_decode(const reader& packed, std::size_t size);

    /**
     * @brief Jazz Jackrabbit RLE (JazzRleCompression): Dynamix RLE, where a copy of 0 bytes copies
     *        the one byte after it and ends the data.
     * @param packed The packed bytes (after their u16 length)
     * @param size The unpacked size
     */
    [[nodiscard]] std::vector<std::uint8_t> jazz_rle_decode(const reader& packed, std::size_t size);

    /**
     * @brief Cover Girl Strip Poker's RLE (PppCompression): 0xFF, a byte and a u16 count repeat the
     *        byte; any other byte is itself. The data's end is the unpacked data's.
     * @param packed The packed bytes
     * @param max_size The most the data may unpack to
     */
    [[nodiscard]] std::vector<std::uint8_t> ppp_rle_decode(const reader& packed, std::size_t max_size);

    /**
     * @brief Mythos' flag RLE (MythosCompression.FlagRleDecode): a flag byte, then data where the
     *        flag, a byte and a count repeat the byte.
     * @param packed The block: u16 size, the flag, the data
     * @param size The unpacked size
     * @return nullopt if the block is not this packing
     */
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> mythos_flag_rle_decode(const reader& packed,
                                                                                 std::size_t size);

    /**
     * @brief Mythos' collapsed transparency (MythosCompression.CollapsedTransparencyDecode): per
     *        row, runs of a count of transparent pixels, then a count of pixels to copy.
     * @param packed The block: u16 size, an unused byte, the data
     * @param size The unpacked size
     * @param width Pixels per row
     * @param transparent The transparent value
     * @return nullopt if the block is not this packing
     */
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> mythos_collapsed_decode(const reader& packed,
                                                                                  std::size_t size, std::size_t width,
                                                                                  std::uint8_t transparent);
}
