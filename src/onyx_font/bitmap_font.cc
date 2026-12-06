//
// Created by igor on 11/12/2025.
//

#include <onyx_font/bitmap_font.hh>

#include <algorithm>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

namespace onyx_font {
    namespace {
        // Codes above a byte are code points: only a unicode font has them
        void check_code_fits(const std::string& name, char32_t code, charset encoding) {
            ENFORCE(code <= 0xFF || encoding == charset::unicode, "Bitmap font", name, ": code",
                    static_cast<std::uint32_t>(code), "needs charset::unicode, its codes are bytes");
        }

        void check_codes_fit(const std::string& name, char32_t last_char, char32_t default_char, char32_t break_char,
                             charset encoding) {
            check_code_fits(name, last_char, encoding);
            check_code_fits(name, default_char, encoding);
            check_code_fits(name, break_char, encoding);
        }
    }

    bitmap_font::bitmap_font() = default;

    bitmap_font::bitmap_font(std::string name,
                             char32_t first_char,
                             char32_t last_char,
                             char32_t default_char,
                             char32_t break_char,
                             font_metrics metrics,
                             std::vector<glyph_spacing> spacing,
                             bitmap_storage storage,
                             charset encoding)
        : m_name(std::move(name)),
          m_first_char(first_char),
          m_last_char(last_char),
          m_default_char(default_char),
          m_break_char(break_char),
          m_charset(encoding),
          m_metrics(metrics),
          m_spacing(std::move(spacing)),
          m_storage(std::move(storage)) {
        ENFORCE(m_first_char <= m_last_char, "Bitmap font", m_name, ": first char",
                static_cast<std::uint32_t>(m_first_char), "is after last char", static_cast<std::uint32_t>(m_last_char));
        const std::size_t count = static_cast<std::size_t>(m_last_char - m_first_char) + 1;
        ENFORCE(m_spacing.size() == count, "Bitmap font", m_name, "has", m_spacing.size(), "spacings for", count,
                "codes");
        ENFORCE(m_storage.glyph_count() == count, "Bitmap font", m_name, "has", m_storage.glyph_count(),
                "glyphs for", count, "codes");
        check_codes_fit(m_name, m_last_char, m_default_char, m_break_char, m_charset);
    }

    bitmap_font::bitmap_font(std::string name,
                             std::vector<code_glyph> codes,
                             char32_t default_char,
                             char32_t break_char,
                             font_metrics metrics,
                             std::vector<glyph_spacing> spacing,
                             bitmap_storage storage,
                             charset encoding)
        : m_name(std::move(name)),
          m_default_char(default_char),
          m_break_char(break_char),
          m_charset(encoding),
          m_metrics(metrics),
          m_spacing(std::move(spacing)),
          m_storage(std::move(storage)),
          m_codes(std::move(codes)) {
        ENFORCE(!m_codes.empty(), "Bitmap font", m_name, ": the code map is empty");
        ENFORCE(m_spacing.size() == m_storage.glyph_count(), "Bitmap font", m_name, "has", m_spacing.size(),
                "spacings for", m_storage.glyph_count(), "glyphs");
        std::sort(m_codes.begin(), m_codes.end(),
                  [](const code_glyph& a, const code_glyph& b) { return a.code < b.code; });
        for (std::size_t i = 0; i < m_codes.size(); i++) {
            ENFORCE(m_codes[i].glyph < m_storage.glyph_count(), "Bitmap font", m_name, ": code",
                    static_cast<std::uint32_t>(m_codes[i].code), "shows glyph", m_codes[i].glyph, "of",
                    m_storage.glyph_count());
            ENFORCE(i == 0 || m_codes[i - 1].code != m_codes[i].code, "Bitmap font", m_name, ": code",
                    static_cast<std::uint32_t>(m_codes[i].code), "is mapped twice");
        }
        m_first_char = m_codes.front().code;
        m_last_char = m_codes.back().code;
        check_codes_fit(m_name, m_last_char, m_default_char, m_break_char, m_charset);
    }

    std::string bitmap_font::get_name() const {
        return m_name;
    }

    char32_t bitmap_font::get_first_char() const {
        return m_first_char;
    }

    char32_t bitmap_font::get_last_char() const {
        return m_last_char;
    }

    char32_t bitmap_font::get_default_char() const {
        return m_default_char;
    }

    char32_t bitmap_font::get_break_char() const {
        return m_break_char;
    }

    charset bitmap_font::get_charset() const {
        return m_charset;
    }

    std::uint8_t bitmap_font::get_bits_per_pixel() const {
        return m_storage.bits_per_pixel();
    }

    std::uint8_t bitmap_font::get_transparent() const {
        return m_storage.transparent();
    }

    const font_metrics& bitmap_font::get_metrics() const {
        return m_metrics;
    }

    std::optional<std::size_t> bitmap_font::find_glyph(char32_t ch) const {
        if (m_codes.empty()) {
            if (ch < m_first_char || ch > m_last_char) {
                return std::nullopt;
            }
            const std::size_t idx = ch - m_first_char;
            if (idx >= m_spacing.size()) {
                return std::nullopt; // an empty font
            }
            return idx;
        }
        const auto it = std::lower_bound(m_codes.begin(), m_codes.end(), ch,
                                         [](const code_glyph& e, char32_t c) { return e.code < c; });
        if (it == m_codes.end() || it->code != ch) {
            return std::nullopt;
        }
        return it->glyph;
    }

    bool bitmap_font::has_glyph(char32_t ch) const {
        return find_glyph(ch).has_value();
    }

    std::size_t bitmap_font::glyph_count() const {
        return m_spacing.size();
    }

    std::vector<code_glyph> bitmap_font::get_codes() const {
        if (!m_codes.empty()) {
            return m_codes;
        }
        std::vector<code_glyph> codes;
        codes.reserve(m_spacing.size());
        for (std::size_t i = 0; i < m_spacing.size(); i++) {
            codes.push_back({static_cast<char32_t>(m_first_char + i), static_cast<std::uint32_t>(i)});
        }
        return codes;
    }

    const glyph_spacing& bitmap_font::get_spacing(char32_t ch) const {
        const auto idx = find_glyph(ch);
        if (!idx) {
            THROW_OUT_OF_RANGE("Character", static_cast<std::uint32_t>(ch), "is not in font", m_name);
        }
        return m_spacing[*idx];
    }

    const glyph_spacing& bitmap_font::get_spacing_at(std::size_t glyph) const {
        if (glyph >= m_spacing.size()) {
            THROW_OUT_OF_RANGE("Glyph", glyph, "is out of range for font", m_name);
        }
        return m_spacing[glyph];
    }

    bitmap_view bitmap_font::get_glyph(char32_t ch) const {
        const auto idx = find_glyph(ch);
        if (!idx) {
            THROW_OUT_OF_RANGE("Character", static_cast<std::uint32_t>(ch), "is not in font", m_name);
        }
        return m_storage.view(*idx);
    }

    bitmap_view bitmap_font::get_glyph_at(std::size_t glyph) const {
        if (glyph >= m_spacing.size()) {
            THROW_OUT_OF_RANGE("Glyph", glyph, "is out of range for font", m_name);
        }
        return m_storage.view(glyph);
    }
}
