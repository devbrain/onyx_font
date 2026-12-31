//
// Created by igor on 06/12/2026.
//

#include "loader/game/game_font.hh"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string_view>
#include <tuple>

#include <failsafe/enforce.hh>

namespace onyx_font::internal::game {

    bool reader::has_tag(std::size_t offset, std::string_view tag) const noexcept {
        if (offset > m_data.size() || tag.size() > m_data.size() - offset) {
            return false;
        }
        return std::equal(tag.begin(), tag.end(), m_data.begin() + static_cast<std::ptrdiff_t>(offset),
                          [](char c, std::uint8_t b) { return static_cast<std::uint8_t>(c) == b; });
    }

    std::vector<std::uint8_t> unpack(const reader& in, std::size_t offset, int width, int height,
                                     int bits_per_pixel, bit_order order, std::size_t stride) {
        ENFORCE(bits_per_pixel == 1 || bits_per_pixel == 2 || bits_per_pixel == 4 || bits_per_pixel == 8);
        in.require(width >= 0 && height >= 0, "glyph size", width, "x", height, "is negative");
        if (stride == 0) {
            stride = packed_row_bytes(width, bits_per_pixel);
        }
        const auto w = static_cast<std::size_t>(width);
        const auto h = static_cast<std::size_t>(height);
        const auto rows = in.bytes(offset, stride * h);
        const auto bpp = static_cast<unsigned>(bits_per_pixel);
        const auto per_byte = 8u / bpp;
        const auto mask = (1u << bpp) - 1u;

        std::vector<std::uint8_t> out(w * h);
        for (std::size_t y = 0; y < h; ++y) {
            for (std::size_t x = 0; x < w; ++x) {
                const unsigned byte = rows[y * stride + x / per_byte];
                unsigned shift = static_cast<unsigned>(x % per_byte) * bpp;
                if (order == bit_order::msb_first) {
                    shift = 8u - shift - bpp;
                }
                out[y * w + x] = static_cast<std::uint8_t>((byte >> shift) & mask);
            }
        }
        return out;
    }

    game_glyph game_glyph::resized(int new_width, int new_height, std::uint8_t fill) const {
        ENFORCE(new_width >= 0 && new_height >= 0);
        game_glyph g;
        g.width = new_width;
        g.height = new_height;
        g.y_offset = y_offset;
        g.gap = gap;
        g.pixels.assign(static_cast<std::size_t>(new_width) * static_cast<std::size_t>(new_height), fill);
        const int w = std::min(width, new_width);
        for (int y = 0; y < std::min(height, new_height); ++y) {
            const auto from = pixels.begin() + static_cast<std::ptrdiff_t>(y) * width;
            std::copy(from, from + w, g.pixels.begin() + static_cast<std::ptrdiff_t>(y) * new_width);
        }
        return g;
    }

    std::optional<int> game_glyph::ink_bottom(std::uint8_t transparent) const {
        if (width <= 0) {
            return std::nullopt;
        }
        const auto w = static_cast<std::size_t>(width);
        for (int row = height - 1; row >= 0; --row) {
            const auto* begin = pixels.data() + static_cast<std::size_t>(row) * w;
            if (std::any_of(begin, begin + w, [transparent](std::uint8_t v) { return v != transparent; })) {
                return y_offset + row + 1;
            }
        }
        return std::nullopt;
    }

    namespace {
        // Ink bottom -> glyphs ending there. Glyphs without ink do not vote, and equal glyphs vote
        // once: fonts fill their unused codes with copies of one glyph (Space Quest V's dot), and the
        // copies would outvote the letters
        std::map<int, int> ink_bottom_votes(std::span<const game_glyph* const> glyphs, std::uint8_t transparent) {
            const auto by_image = [](const game_glyph* a, const game_glyph* b) {
                return std::tie(a->width, a->height, a->y_offset, a->pixels)
                       < std::tie(b->width, b->height, b->y_offset, b->pixels);
            };
            std::set<const game_glyph*, decltype(by_image)> voted(by_image);
            std::map<int, int> votes;
            for (const auto* g : glyphs) {
                if (!voted.insert(g).second) {
                    continue;
                }
                if (const auto bottom = g->ink_bottom(transparent)) {
                    ++votes[*bottom];
                }
            }
            return votes;
        }

        // The row with the most votes; ties go to the lower row
        std::optional<int> most_voted(const std::map<int, int>& votes) {
            std::optional<int> best;
            int best_votes = 0;
            for (auto it = votes.rbegin(); it != votes.rend(); ++it) {
                if (it->second > best_votes) {
                    best_votes = it->second;
                    best = it->first;
                }
            }
            return best;
        }

        // The digits and the lowercase letters that sit on the baseline (no descenders)
        constexpr std::u32string_view reference_codes = U"0123456789abcdehiklmnorstuvwxz";
        constexpr int min_reference_votes = 5;
    }

    std::optional<int> most_common_ink_bottom(std::span<const game_glyph> glyphs, std::uint8_t transparent) {
        std::vector<const game_glyph*> all;
        all.reserve(glyphs.size());
        for (const auto& g : glyphs) {
            all.push_back(&g);
        }
        return most_voted(ink_bottom_votes(all, transparent));
    }

    std::optional<int> guess_baseline(std::span<const game_glyph> glyphs, std::span<const std::size_t> reference,
                                      std::uint8_t transparent) {
        // Capitals and the other signs can outvote the letters: Sherlock Holmes's capitals dip below
        // the line, Red Alert 2's ideographs fill the cell
        std::vector<const game_glyph*> chosen;
        chosen.reserve(reference.size());
        for (const auto i : reference) {
            ENFORCE(i < glyphs.size(), "reference glyph", i, "is past the", glyphs.size(), "glyphs");
            chosen.push_back(&glyphs[i]);
        }
        const auto votes = ink_bottom_votes(chosen, transparent);
        int total = 0;
        int top = 0;
        for (const auto& [row, count] : votes) {
            total += count;
            top = std::max(top, count);
        }
        if (total >= min_reference_votes && top * 3 >= total * 2) {
            return most_voted(votes);
        }
        return most_common_ink_bottom(glyphs, transparent);
    }

    namespace {
        std::uint16_t to_u16(int v, const font_desc& desc, const char* what) {
            ENFORCE(v >= 0 && v <= std::numeric_limits<std::uint16_t>::max(), desc.name, ":", what, v,
                    "is out of range");
            return static_cast<std::uint16_t>(v);
        }

        std::int16_t to_i16(int v, const font_desc& desc, const char* what) {
            ENFORCE(v >= std::numeric_limits<std::int16_t>::min() && v <= std::numeric_limits<std::int16_t>::max(),
                    desc.name, ":", what, v, "is out of range");
            return static_cast<std::int16_t>(v);
        }

        struct built_glyphs {
            font_metrics metrics;
            std::vector<glyph_spacing> spacing;
            bitmap_storage storage;
        };

        // reference: the glyphs drawing reference_codes (see guess_baseline)
        built_glyphs build(const font_desc& desc, const std::vector<game_glyph>& glyphs,
                           std::span<const std::size_t> reference) {
            built_glyphs out;
            bitmap_builder builder(bit_order::msb_first, desc.bits_per_pixel, desc.transparent);
            builder.reserve_glyphs(glyphs.size());
            const unsigned top = (1u << desc.bits_per_pixel) - 1u;

            // Ink below the font's height makes the cell taller; rows without ink do not
            int cell_height = desc.cell_height;
            for (const auto& g : glyphs) {
                ENFORCE(g.width >= 0 && g.height >= 0 && g.y_offset >= 0, desc.name, ": glyph", g.width, "x",
                        g.height, "at", g.y_offset);
                ENFORCE(g.pixels.size() == static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height));
                if (const auto bottom = g.ink_bottom(desc.transparent)) {
                    cell_height = std::max(cell_height, *bottom);
                }
            }

            int max_width = 0;
            long width_sum = 0;
            int drawn = 0;
            for (const auto& g : glyphs) {
                // Rows past the cell hold no ink: they are left out
                const int bottom = g.height > 0 ? std::min(g.y_offset + g.height, cell_height) : 0;
                max_width = std::max(max_width, g.width);
                if (g.width > 0) {
                    width_sum += g.width;
                    ++drawn;
                }

                // Drawn from the cell top: the offset becomes transparent rows
                auto writer = builder.reserve_glyph(to_u16(g.width, desc, "glyph width"),
                                                    to_u16(bottom, desc, "glyph bottom"));
                for (int y = 0; g.y_offset + y < bottom; ++y) {
                    for (int x = 0; x < g.width; ++x) {
                        const auto v = g.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(g.width)
                                                + static_cast<std::size_t>(x)];
                        ENFORCE(v <= top, desc.name, ": pixel value", static_cast<unsigned>(v), "needs more than",
                                static_cast<unsigned>(desc.bits_per_pixel), "bits");
                        writer.set_value(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(g.y_offset + y), v);
                    }
                }

                glyph_spacing spacing;
                spacing.b_space = static_cast<std::uint16_t>(g.width);
                if (const int gap = desc.gap + g.gap; gap != 0) {
                    spacing.c_space = to_i16(gap, desc, "gap");
                }
                out.spacing.push_back(spacing);
            }
            out.storage = std::move(builder).build();

            auto& m = out.metrics;
            m.pixel_height = to_u16(cell_height, desc, "cell height");
            const auto baseline = guess_baseline(glyphs, reference, desc.transparent);
            m.ascent = to_u16(std::clamp(baseline.value_or(cell_height), 0, cell_height), desc, "ascent");
            m.external_leading = to_u16(std::max(0, desc.line_gap), desc, "line gap");
            m.max_width = to_u16(max_width, desc, "width");
            m.avg_width = drawn > 0
                              ? to_u16(static_cast<int>(std::lround(static_cast<double>(width_sum) / drawn)), desc,
                                       "width")
                              : 0;
            return out;
        }

        // '?' if the font draws it, else its first code
        template<typename Has>
        char32_t default_of(char32_t first, Has&& has) {
            return has(U'?') ? U'?' : first;
        }
    }

    bitmap_font make_font(const font_desc& desc, char32_t first, std::vector<game_glyph> glyphs) {
        ENFORCE(!glyphs.empty(), desc.name, ": no glyphs");
        const auto last = static_cast<char32_t>(first + glyphs.size() - 1);
        std::vector<std::size_t> reference;
        for (const auto c : reference_codes) {
            if (c >= first && c <= last) {
                reference.push_back(static_cast<std::size_t>(c - first));
            }
        }
        auto built = build(desc, glyphs, reference);
        const auto def = default_of(first, [first, last](char32_t c) { return c >= first && c <= last; });
        const char32_t space = U' ';
        return {desc.name, first, last, def, space, built.metrics, std::move(built.spacing),
                std::move(built.storage), desc.encoding};
    }

    bitmap_font make_font(const font_desc& desc, std::vector<code_glyph> codes, std::vector<game_glyph> glyphs) {
        ENFORCE(!codes.empty(), desc.name, ": no codes");
        std::vector<std::size_t> reference;
        for (const auto& e : codes) {
            if (reference_codes.find(e.code) != std::u32string_view::npos) {
                reference.push_back(e.glyph);
            }
        }
        auto built = build(desc, glyphs, reference);
        const auto first = std::min_element(codes.begin(), codes.end(),
                                            [](const code_glyph& a, const code_glyph& b) { return a.code < b.code; })
                               ->code;
        const auto def = default_of(first, [&codes](char32_t c) {
            return std::any_of(codes.begin(), codes.end(), [c](const code_glyph& e) { return e.code == c; });
        });
        return {desc.name, std::move(codes), def, U' ', built.metrics, std::move(built.spacing),
                std::move(built.storage), desc.encoding};
    }
}
