//
// Created by igor on 06/12/2026.
//
// The compression schemes of the game font formats (ported from Nyerguds' Westwood Font Editor
// 1.15, WTFPL). Each unpacks exactly the size its format names: data that ends first, or codes
// that make no sense, throw.
//

#pragma once

#include "loader/game/game_font.hh"

#include <cstddef>
#include <cstdint>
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
}
