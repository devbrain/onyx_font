//
// Created by igor on 06/12/2026.
//

#include "loader/game/decompress.hh"

#include <algorithm>
#include <optional>

namespace onyx_font::internal::game {

    std::vector<std::uint8_t> dynamix_rle_decode(const reader& packed, std::size_t size) {
        std::vector<std::uint8_t> out;
        out.reserve(size);
        std::size_t at = 0;
        while (out.size() < size) {
            packed.require(at < packed.size(), "the RLE data ends after", out.size(), "of", size, "bytes");
            const unsigned code = packed.u8(at);
            packed.require((code & 0x7Fu) != 0, "an RLE run of no bytes at", at);
            ++at;
            // A run past the unpacked size is cut there
            const std::size_t run = std::min<std::size_t>(code & 0x7Fu, size - out.size());
            if ((code & 0x80u) != 0) {
                out.insert(out.end(), run, packed.u8(at));
                ++at;
            } else {
                const auto bytes = packed.bytes(at, run);
                out.insert(out.end(), bytes.begin(), bytes.end());
                at += run;
            }
        }
        return out;
    }

    namespace {
        // A dictionary entry: its prefix's code and its last byte, as LZW builds them
        struct lzw_entry {
            std::uint16_t prefix = 0;
            std::uint8_t first = 0;
            std::uint8_t last = 0;
            std::uint32_t length = 0;
        };

        // Reads codes from the lowest bit of each byte up
        class bit_reader {
        public:
            explicit bit_reader(std::span<const std::uint8_t> data) noexcept
                : m_data(data) {
            }

            /// The next @p count bits, nullopt where the data ends first
            std::optional<unsigned> read(unsigned count) {
                if (count > remaining()) {
                    return std::nullopt;
                }
                unsigned value = 0;
                for (unsigned i = 0; i < count; ++i, ++m_bit) {
                    value |= ((static_cast<unsigned>(m_data[m_bit >> 3]) >> (m_bit & 7u)) & 1u) << i;
                }
                return value;
            }

            /// Skips @p count bits; false where the data ends first
            bool skip(std::size_t count) {
                if (count > remaining()) {
                    return false;
                }
                m_bit += count;
                return true;
            }

        private:
            [[nodiscard]] std::size_t remaining() const noexcept { return m_data.size() * 8 - m_bit; }

            std::span<const std::uint8_t> m_data;
            std::size_t m_bit = 0;
        };
    }

    std::vector<std::uint8_t> dynamix_lzw_decode(const reader& packed, std::size_t size) {
        constexpr unsigned reset_code = 0x100;
        constexpr unsigned first_entry = 0x101;
        constexpr unsigned max_bits = 12;

        std::vector<lzw_entry> dict(1u << max_bits);
        for (unsigned i = 0; i < 0x100; ++i) {
            const auto byte = static_cast<std::uint8_t>(i);
            dict[i] = {0, byte, byte, 1};
        }

        unsigned dict_size = 0;
        unsigned dict_max = 0;
        unsigned code_size = 0;
        unsigned cache_bits = 0; // bits read in the current block of 8 codes
        bool full = false;
        std::optional<unsigned> prev; // the code before, none at the start and after a reset
        const auto reset = [&] {
            dict_size = first_entry;
            dict_max = 0x200;
            code_size = 9;
            cache_bits = 0;
            full = false;
            prev.reset();
        };

        std::vector<std::uint8_t> string; // the bytes of the current code
        const auto spell = [&](unsigned code) {
            string.resize(dict[code].length);
            for (auto i = string.size(); i-- > 0; code = dict[code].prefix) {
                string[i] = dict[code].last;
            }
        };

        bit_reader bits(packed.data());
        std::vector<std::uint8_t> out;
        out.reserve(size);
        reset();
        while (out.size() < size) {
            const auto read = bits.read(code_size);
            packed.require(read.has_value(), "the LZW data ends after", out.size(), "of", size, "bytes");
            const unsigned code = *read;
            cache_bits += code_size;
            if (cache_bits >= code_size * 8) {
                cache_bits -= code_size * 8;
            }
            if (code == reset_code) {
                // Dynamix pads the block of 8 codes a reset ends
                if (cache_bits > 0) {
                    packed.require(bits.skip(code_size * 8 - cache_bits), "the LZW data ends in the padding after a reset");
                }
                reset();
                continue;
            }

            if (code < dict_size) {
                spell(code);
            } else {
                // The entry being made: the code before and its own first byte
                packed.require(code == dict_size && prev.has_value(), "LZW code", code, "is not in the dictionary of",
                               dict_size, "entries");
                spell(*prev);
                string.push_back(string.front());
            }
            const auto take = std::min(string.size(), size - out.size());
            out.insert(out.end(), string.begin(), string.begin() + static_cast<std::ptrdiff_t>(take));

            if (prev && !full) {
                if (dict_size == dict_max && code_size == max_bits) {
                    full = true;
                } else {
                    const auto& before = dict[*prev];
                    dict[dict_size] = {static_cast<std::uint16_t>(*prev), before.first, string.front(), before.length + 1};
                    ++dict_size;
                    cache_bits = 0;
                    if (dict_size == dict_max && code_size < max_bits) {
                        dict_max *= 2;
                        ++code_size;
                    }
                }
            }
            prev = code;
        }
        return out;
    }
}
