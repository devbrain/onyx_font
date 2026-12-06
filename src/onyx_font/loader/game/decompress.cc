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
        constexpr unsigned no_code = ~0u;
        unsigned prev = no_code; // the code before; none at the start and after a reset
        const auto reset = [&] {
            dict_size = first_entry;
            dict_max = 0x200;
            code_size = 9;
            cache_bits = 0;
            full = false;
            prev = no_code;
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
                packed.require(code == dict_size && prev != no_code, "LZW code", code, "is not in the dictionary of",
                               dict_size, "entries");
                spell(prev);
                string.push_back(string.front());
            }
            const auto take = std::min(string.size(), size - out.size());
            out.insert(out.end(), string.begin(), string.begin() + static_cast<std::ptrdiff_t>(take));

            if (prev != no_code && !full) {
                if (dict_size == dict_max && code_size == max_bits) {
                    full = true;
                } else {
                    const auto& before = dict[prev];
                    dict[dict_size] = {static_cast<std::uint16_t>(prev), before.first, string.front(), before.length + 1};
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

    std::vector<std::uint8_t> jazz_rle_decode(const reader& packed, std::size_t size) {
        std::vector<std::uint8_t> out;
        out.reserve(size);
        std::size_t at = 0;
        bool ended = false;
        while (out.size() < size && !ended) {
            packed.require(at < packed.size(), "the RLE data ends after", out.size(), "of", size, "bytes");
            const unsigned code = packed.u8(at);
            ++at;
            std::size_t run = code & 0x7Fu;
            if (run == 0) {
                // The end: a copy of the last byte
                packed.require((code & 0x80u) == 0, "an RLE repeat of no bytes at", at - 1);
                run = 1;
                ended = true;
            }
            run = std::min(run, size - out.size());
            if ((code & 0x80u) != 0) {
                out.insert(out.end(), run, packed.u8(at));
                ++at;
            } else {
                const auto bytes = packed.bytes(at, run);
                out.insert(out.end(), bytes.begin(), bytes.end());
                at += run;
            }
        }
        packed.require(out.size() == size, "the RLE data ends after", out.size(), "of", size, "bytes");
        return out;
    }

    std::vector<std::uint8_t> ppp_rle_decode(const reader& packed, std::size_t max_size) {
        constexpr std::uint8_t flag = 0xFF;
        std::vector<std::uint8_t> out;
        for (std::size_t at = 0; at < packed.size();) {
            const auto byte = packed.u8(at);
            if (byte != flag) {
                packed.require(out.size() < max_size, "the RLE data unpacks to more than", max_size, "bytes");
                out.push_back(byte);
                ++at;
                continue;
            }
            packed.require(at + 3 < packed.size(), "the RLE data ends in a repeat at", at);
            const auto value = packed.u8(at + 1);
            const std::size_t count = packed.u16(at + 2);
            packed.require(count <= max_size - out.size(), "the RLE data unpacks to more than", max_size, "bytes");
            out.insert(out.end(), count, value);
            at += 4;
        }
        return out;
    }

    std::optional<std::vector<std::uint8_t>> mythos_flag_rle_decode(const reader& packed, std::size_t size) {
        if (packed.size() < 3) {
            return std::nullopt;
        }
        const auto flag = packed.u8(2);
        std::vector<std::uint8_t> out;
        out.reserve(size);
        for (std::size_t at = 3; at < packed.size();) {
            const auto byte = packed.u8(at++);
            if (byte != flag) {
                if (out.size() == size) {
                    return std::nullopt;
                }
                out.push_back(byte);
                continue;
            }
            if (at + 1 >= packed.size()) {
                return std::nullopt;
            }
            const auto value = packed.u8(at);
            const std::size_t count = packed.u8(at + 1);
            at += 2;
            if (count > size - out.size()) {
                return std::nullopt;
            }
            out.insert(out.end(), count, value);
        }
        if (out.size() != size) {
            return std::nullopt;
        }
        return out;
    }

    std::optional<std::vector<std::uint8_t>> mythos_collapsed_decode(const reader& packed, std::size_t size,
                                                                     std::size_t width, std::uint8_t transparent) {
        if (width == 0) {
            return size == 0 ? std::optional<std::vector<std::uint8_t>>{std::vector<std::uint8_t>{}} : std::nullopt;
        }
        std::vector<std::uint8_t> out;
        out.reserve(size);
        std::size_t line_end = width;
        // A row ends exactly at its width; the next run starts the next row
        const auto row_ended = [&]() -> std::optional<bool> {
            if (out.size() < line_end) {
                return false;
            }
            if (out.size() != line_end) {
                return std::nullopt;
            }
            line_end += width;
            return true;
        };
        for (std::size_t at = 3; at < packed.size();) {
            const std::size_t fill = packed.u8(at++);
            if (fill > size - out.size()) {
                return std::nullopt;
            }
            out.insert(out.end(), fill, transparent);
            const auto ended = row_ended();
            if (!ended) {
                return std::nullopt;
            }
            if (*ended) {
                continue;
            }
            if (at >= packed.size()) {
                break;
            }
            const std::size_t copy = packed.u8(at++);
            if (copy > packed.size() - at || copy > size - out.size()) {
                return std::nullopt;
            }
            const auto bytes = packed.bytes(at, copy);
            out.insert(out.end(), bytes.begin(), bytes.end());
            at += copy;
            if (!row_ended()) {
                return std::nullopt;
            }
        }
        if (out.size() != size) {
            return std::nullopt;
        }
        return out;
    }
}
