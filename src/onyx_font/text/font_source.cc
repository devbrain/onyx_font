//
// Created by igor on 21/12/2025.
// Rewritten 2026-05-11 to PIMPL the TTF/FreeType dependency.
//

#include <onyx_font/text/font_source.hh>

#if defined(ONYX_FONT_HAS_LOADER_TTF)
#include <onyx_font/ttf_font.hh>
#include <onyx_font/utils/freetype_font.hh>
#endif

#include <euler/dda/line_iterator.hh>
#include <euler/dda/aa_line_iterator.hh>
#include <euler/dda/thick_line_iterator.hh>
#include <euler/coordinates/point2.hh>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>

namespace onyx_font {

// ---------------------------------------------------------------------------
// Internal storage.
//
// `kind` discriminates the three legal shapes. Borrowed cases hold raw
// pointers; the owned TTF case holds the byte buffer + ttf_font + freetype
// rasterizer. This is the only place in the library that names freetype_font
// directly, so disabling LOADER_TTF removes the entire dependency chain
// without touching public headers.
// ---------------------------------------------------------------------------
struct font_source::impl {
    enum class kind { none, bitmap, vector, ttf };

    kind k = kind::none;

    const bitmap_font* bm = nullptr;
    const vector_font* vec = nullptr;
    std::optional<code_page> page;                 ///< overrides the 8-bit font's charset

#if defined(ONYX_FONT_HAS_LOADER_TTF)
    const ttf_font* tt = nullptr;                  ///< borrowing variant
    std::vector<std::uint8_t> owned_bytes;         ///< owning variant: TTF bytes
    std::unique_ptr<ttf_font> owned_ttf;           ///< owning variant: parsed TTF
    std::unique_ptr<freetype_font> rasterizer;     ///< present iff k == ttf
#endif
};

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------
font_source::font_source() : m_impl(std::make_unique<impl>()) {}
font_source::~font_source() = default;
font_source::font_source(font_source&&) noexcept = default;
font_source& font_source::operator=(font_source&&) noexcept = default;

font_source font_source::from_bitmap(const bitmap_font& font) {
    font_source source;
    source.m_impl->k = impl::kind::bitmap;
    source.m_impl->bm = &font;
    return source;
}

font_source font_source::from_vector(const vector_font& font) {
    font_source source;
    source.m_impl->k = impl::kind::vector;
    source.m_impl->vec = &font;
    return source;
}

#if defined(ONYX_FONT_HAS_LOADER_TTF)
font_source font_source::from_ttf(const ttf_font& font) {
    font_source source;
    source.m_impl->k = impl::kind::ttf;
    source.m_impl->tt = &font;
    source.m_impl->rasterizer = std::make_unique<freetype_font>(
        font.data(), font.font_index());
    return source;
}

font_source font_source::from_ttf_bytes(std::vector<std::uint8_t> bytes,
                                        int font_index) {
    font_source source;
    if (bytes.empty()) {
        return source;  // is_valid() == false
    }
    try {
        source.m_impl->owned_bytes = std::move(bytes);
        std::span<const std::uint8_t> data(source.m_impl->owned_bytes.data(),
                                           source.m_impl->owned_bytes.size());
        source.m_impl->owned_ttf = std::make_unique<ttf_font>(data, font_index);
        if (!source.m_impl->owned_ttf->is_valid()) {
            source.m_impl->owned_ttf.reset();
            source.m_impl->owned_bytes.clear();
            return source;
        }
        source.m_impl->rasterizer = std::make_unique<freetype_font>(
            data, font_index);
        source.m_impl->tt = source.m_impl->owned_ttf.get();
        source.m_impl->k = impl::kind::ttf;
    } catch (...) {
        source.m_impl->owned_ttf.reset();
        source.m_impl->rasterizer.reset();
        source.m_impl->owned_bytes.clear();
        source.m_impl->k = impl::kind::none;
    }
    return source;
}
#endif  // ONYX_FONT_HAS_LOADER_TTF

bool font_source::is_valid() const {
    return m_impl && m_impl->k != impl::kind::none;
}

void font_source::set_code_page(std::optional<code_page> page) {
    m_impl->page = page;
}

void font_source::set_monochrome(bool on) {
#if defined(ONYX_FONT_HAS_LOADER_TTF)
    if (m_impl->rasterizer) {
        m_impl->rasterizer->set_monochrome(on);
    }
#else
    (void)on;
#endif
}

const code_page* font_source::page() const {
    return m_impl->page ? &*m_impl->page : nullptr;
}

font_source_type font_source::type() const {
    switch (m_impl->k) {
        case impl::kind::bitmap: return font_source_type::bitmap;
        case impl::kind::vector: return font_source_type::vector;
        case impl::kind::ttf:    return font_source_type::outline;
        case impl::kind::none:   break;
    }
    return font_source_type::bitmap;  // arbitrary default; is_valid() is the gate
}

// ---------------------------------------------------------------------------
// Glyph lookup for 8-bit fonts: code points become glyph codes through the
// font's character set.
// ---------------------------------------------------------------------------
namespace {

// The glyph code of a code point: through the caller's code page if one is set, else the font's charset
std::optional<std::uint8_t> encode(charset set, const code_page* page, char32_t codepoint) {
    return page ? encode_char(*page, codepoint) : encode_char(set, codepoint);
}

// The glyph code of a code point in a bitmap font: the code point itself in a font keyed by code point,
// else its byte (see encode); nullopt if the character set has no such character.
std::optional<char32_t> bitmap_code_of(const bitmap_font& font, const code_page* page, char32_t codepoint) {
    if (font.get_charset() == charset::unicode) return codepoint;
    if (const auto ch = encode(font.get_charset(), page, codepoint)) return *ch;
    return std::nullopt;
}

// The glyph code to draw for a code point: its own if the font has it, else
// the font's default character; nullopt if the character set has no such
// character, or neither code is in the font.
std::optional<char32_t> bitmap_code(const bitmap_font& font, const code_page* page, char32_t codepoint) {
    const auto ch = bitmap_code_of(font, page, codepoint);
    if (!ch) return std::nullopt;
    if (font.has_glyph(*ch)) return ch;
    if (font.has_glyph(font.get_default_char())) return font.get_default_char();
    return std::nullopt;
}

// The glyph to draw for a code point, same rules as bitmap_code.
const vector_glyph* vector_glyph_of(const vector_font& font, const code_page* page, char32_t codepoint) {
    const auto ch = encode(font.get_charset(), page, codepoint);
    if (!ch) return nullptr;
    if (const vector_glyph* glyph = font.get_glyph(*ch)) return glyph;
    return font.get_glyph(font.get_default_char());
}

} // namespace

// ---------------------------------------------------------------------------
// Metrics / queries
// ---------------------------------------------------------------------------
bool font_source::has_glyph(char32_t codepoint) const {
    switch (m_impl->k) {
        case impl::kind::bitmap: {
            const auto& font = *m_impl->bm;
            const auto ch = bitmap_code_of(font, page(), codepoint);
            return ch && font.has_glyph(*ch);
        }
        case impl::kind::vector: {
            const auto ch = encode(m_impl->vec->get_charset(), page(), codepoint);
            return ch && m_impl->vec->has_glyph(*ch);
        }
        case impl::kind::ttf:
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            return m_impl->tt->has_glyph(static_cast<std::uint32_t>(codepoint));
#else
            return false;
#endif
        case impl::kind::none:
            return false;
    }
    return false;
}

char32_t font_source::default_char() const {
    switch (m_impl->k) {
        case impl::kind::bitmap: {
            const auto& font = *m_impl->bm;
            if (font.get_charset() == charset::unicode) return font.get_default_char();
            // The default of an 8-bit font is a byte (bitmap_font checks)
            const auto code = static_cast<std::uint8_t>(font.get_default_char());
            return m_impl->page ? decode_char(*m_impl->page, code) : decode_char(font.get_charset(), code);
        }
        case impl::kind::vector:
            return m_impl->page ? decode_char(*m_impl->page, m_impl->vec->get_default_char())
                                : decode_char(m_impl->vec->get_charset(), m_impl->vec->get_default_char());
        case impl::kind::ttf:    return U'?';
        case impl::kind::none:   return U'?';
    }
    return U'?';
}

scaled_metrics font_source::get_scaled_metrics(float size) const {
    scaled_metrics result;

    switch (m_impl->k) {
        case impl::kind::bitmap: {
            const auto& metrics = m_impl->bm->get_metrics();
            result.ascent = static_cast<float>(metrics.ascent);
            result.descent = static_cast<float>(metrics.pixel_height - metrics.ascent);
            result.line_gap = static_cast<float>(metrics.external_leading);
            result.line_height = static_cast<float>(metrics.pixel_height + metrics.external_leading);
            break;
        }
        case impl::kind::vector: {
            const auto& metrics = m_impl->vec->get_metrics();
            float scale = size / static_cast<float>(metrics.pixel_height);
            result.ascent = static_cast<float>(metrics.ascent) * scale;
            result.descent = static_cast<float>(-metrics.descent) * scale;
            result.line_gap = 0;
            result.line_height = size;
            break;
        }
        case impl::kind::ttf: {
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            auto ttf_metrics = m_impl->tt->get_metrics(size);
            result.ascent = ttf_metrics.ascent;
            result.descent = -ttf_metrics.descent;
            result.line_gap = ttf_metrics.line_gap;
            result.line_height = result.ascent + result.descent + result.line_gap;
#endif
            break;
        }
        case impl::kind::none:
            break;
    }

    return result;
}

glyph_metrics font_source::get_glyph_metrics(char32_t codepoint, float size) const {
    glyph_metrics result;

    switch (m_impl->k) {
        case impl::kind::bitmap: {
            const auto& font = *m_impl->bm;
            const auto code = bitmap_code(font, page(), codepoint);
            if (!code) return result;
            const char32_t ch = *code;

            const auto& spacing = font.get_spacing(ch);
            bitmap_view glyph = font.get_glyph(ch);

            result.width = static_cast<float>(glyph.width());
            result.height = static_cast<float>(glyph.height());
            result.bearing_x = spacing.a_space ? static_cast<float>(*spacing.a_space) : 0.0f;
            result.bearing_y = static_cast<float>(font.get_metrics().ascent);

            float advance = 0;
            if (spacing.a_space) advance += static_cast<float>(*spacing.a_space);
            if (spacing.b_space) {
                advance += static_cast<float>(*spacing.b_space);
            } else {
                advance += static_cast<float>(glyph.width());
            }
            if (spacing.c_space) advance += static_cast<float>(*spacing.c_space);
            result.advance_x = advance;
            break;
        }
        case impl::kind::vector: {
            const auto& font = *m_impl->vec;
            const vector_glyph* glyph = vector_glyph_of(font, page(), codepoint);
            if (!glyph) return result;

            const auto& metrics = font.get_metrics();
            float scale = size / static_cast<float>(metrics.pixel_height);

            result.advance_x = static_cast<float>(glyph->width) * scale;

            // The box of the segments drawn, walked as rasterize_vector walks them: moves and segments
            // after an END take no ink, so they do not count
            int min_x = INT_MAX, min_y = INT_MAX, max_x = INT_MIN, max_y = INT_MIN;
            int pen_x = 0, pen_y = 0;
            bool pen_down = true;
            const auto take = [&](int px, int py) {
                min_x = std::min(min_x, px);
                min_y = std::min(min_y, py);
                max_x = std::max(max_x, px);
                max_y = std::max(max_y, py);
            };
            for (const auto& cmd : glyph->strokes) {
                switch (cmd.type) {
                    case stroke_type::MOVE_TO:
                        pen_x += cmd.dx;
                        pen_y += cmd.dy;
                        pen_down = true;
                        break;
                    case stroke_type::LINE_TO:
                        if (pen_down) {
                            take(pen_x, pen_y);
                            take(pen_x + cmd.dx, pen_y + cmd.dy);
                        }
                        pen_x += cmd.dx;
                        pen_y += cmd.dy;
                        break;
                    case stroke_type::END:
                        pen_down = false;
                        break;
                }
            }
            if (min_x > max_x) {
                break; // nothing drawn (a space): an advance, no box
            }

            // Strokes are one pixel wide: their ink starts at the scaled centre lines and reaches one pixel
            // past them
            result.bearing_x = static_cast<float>(min_x) * scale;
            result.bearing_y = static_cast<float>(-min_y) * scale;
            result.width = static_cast<float>(max_x - min_x) * scale + 1.0f;
            result.height = static_cast<float>(max_y - min_y) * scale + 1.0f;
            break;
        }
        case impl::kind::ttf: {
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            if (m_impl->rasterizer && m_impl->rasterizer->monochrome()) {
                // Hinted for 1-bit pixels, a glyph's bitmap can sit a pixel off the outline's metrics: its own
                // place and size are the ones that hold
                if (auto bitmap = m_impl->rasterizer->rasterize(static_cast<std::uint32_t>(codepoint), size)) {
                    result.advance_x = bitmap->advance_x;
                    result.bearing_x = static_cast<float>(bitmap->offset_x);
                    result.bearing_y = static_cast<float>(-bitmap->offset_y);
                    result.width = static_cast<float>(bitmap->width);
                    result.height = static_cast<float>(bitmap->height);
                }
                break;
            }
            auto ttf_metrics = m_impl->tt->get_glyph_metrics(
                static_cast<std::uint32_t>(codepoint), size);
            if (ttf_metrics) {
                result.advance_x = ttf_metrics->advance_x;
                result.bearing_x = ttf_metrics->bearing_x;
                result.bearing_y = ttf_metrics->bearing_y;
                result.width = ttf_metrics->width;
                result.height = ttf_metrics->height;
            }
#endif
            break;
        }
        case impl::kind::none:
            break;
    }

    return result;
}

float font_source::get_kerning(char32_t first, char32_t second, float size) const {
#if defined(ONYX_FONT_HAS_LOADER_TTF)
    if (m_impl->k == impl::kind::ttf) {
        return m_impl->tt->get_kerning(
            static_cast<std::uint32_t>(first),
            static_cast<std::uint32_t>(second),
            size);
    }
#else
    (void)first; (void)second; (void)size;
#endif
    return 0.0f;
}

float font_source::native_size() const {
    if (m_impl->k == impl::kind::bitmap) {
        return static_cast<float>(m_impl->bm->get_metrics().pixel_height);
    }
    return 0.0f;
}

// ---------------------------------------------------------------------------
// Rasterization
// ---------------------------------------------------------------------------
namespace {

// Every rasterizer writes through this: the target only ever sees pixels inside [0, width) x [0, height)
inline void put_clipped(void* target, int x, int y, std::uint8_t alpha,
                        void (*put_pixel)(void*, int, int, std::uint8_t),
                        int width, int height) {
    if (x >= 0 && x < width && y >= 0 && y < height) {
        put_pixel(target, x, y, alpha);
    }
}

// The line drawers take their end points relative to the pen and add the pen (whole pixels) to the pixels they
// emit: a glyph's pixels are worked out the same wherever it is drawn, not with float rounding that depends on
// how far from the target's origin it lies.

void draw_line_aa(void* target, int origin_x, int origin_y, float x0, float y0, float x1, float y1,
                  void (*put_pixel)(void*, int, int, std::uint8_t),
                  int width, int height) {
    euler::point2f start{x0, y0};
    euler::point2f end{x1, y1};

    auto line = euler::dda::make_aa_line_iterator(start, end);
    while (line != euler::dda::aa_line_iterator<float>::end()) {
        auto pixel = *line;
        const auto alpha = static_cast<std::uint8_t>(std::lround(std::clamp(pixel.coverage, 0.0f, 1.0f) * 255.0f));
        if (alpha > 0) {
            put_clipped(target, origin_x + static_cast<int>(pixel.pos.x), origin_y + static_cast<int>(pixel.pos.y),
                        alpha, put_pixel, width, height);
        }
        ++line;
    }
}

void draw_line_thick(void* target, int origin_x, int origin_y, float x0, float y0, float x1, float y1,
                     float thickness,
                     void (*put_pixel)(void*, int, int, std::uint8_t),
                     int width, int height) {
    euler::point2f start{x0, y0};
    euler::point2f end{x1, y1};

    auto line = euler::dda::thick_line_iterator<float>(start, end, thickness);
    while (line != euler::dda::thick_line_iterator<float>::end()) {
        auto pixel = *line;
        put_clipped(target, origin_x + pixel.pos.x, origin_y + pixel.pos.y, 255, put_pixel, width, height);
        ++line;
    }
}

// shear_x = x + shear * (origin_y - y); points above baseline shift right
inline float apply_shear(float x, float y, float origin_y, float shear) {
    return x + shear * (origin_y - y);
}

void rasterize_bitmap(const bitmap_font& font, const code_page* page, char32_t codepoint,
                      void* target, int x, int y,
                      void (*put_pixel)(void*, int, int, std::uint8_t),
                      int width, int height) {
    const auto code = bitmap_code(font, page, codepoint);
    if (!code) return;
    const char32_t ch = *code;

    const auto& spacing = font.get_spacing(ch);
    bitmap_view glyph = font.get_glyph(ch);

    int glyph_x = x;
    if (spacing.a_space) {
        glyph_x += *spacing.a_space;
    }

    int glyph_y = y - static_cast<int>(font.get_metrics().ascent);

    for (std::uint16_t gy = 0; gy < glyph.height(); ++gy) {
        for (std::uint16_t gx = 0; gx < glyph.width(); ++gx) {
            if (glyph.pixel(gx, gy)) {
                put_clipped(target, glyph_x + gx, glyph_y + gy, 255, put_pixel, width, height);
            }
        }
    }
}

void rasterize_vector(const vector_font& font, const code_page* page, char32_t codepoint, float size,
                      void* target, int x, int y,
                      void (*put_pixel)(void*, int, int, std::uint8_t),
                      int width, int height) {
    const vector_glyph* glyph = vector_glyph_of(font, page, codepoint);
    if (!glyph) return;

    const auto& metrics = font.get_metrics();
    float scale = size / static_cast<float>(metrics.pixel_height);

    // Relative to the pen (see draw_line_aa)
    float pen_x = 0.0f;
    float pen_y = 0.0f;
    bool pen_down = true;

    for (const auto& cmd : glyph->strokes) {
        switch (cmd.type) {
            case stroke_type::MOVE_TO: {
                pen_x += static_cast<float>(cmd.dx) * scale;
                pen_y += static_cast<float>(cmd.dy) * scale;
                pen_down = true;
                break;
            }
            case stroke_type::LINE_TO: {
                float new_x = pen_x + static_cast<float>(cmd.dx) * scale;
                float new_y = pen_y + static_cast<float>(cmd.dy) * scale;
                if (pen_down) {
                    draw_line_aa(target, x, y, pen_x, pen_y, new_x, new_y,
                                 put_pixel, width, height);
                }
                pen_x = new_x;
                pen_y = new_y;
                break;
            }
            case stroke_type::END:
                pen_down = false;
                break;
        }
    }
}

void rasterize_styled_vector(const vector_font& font, const code_page* page, char32_t codepoint, float size,
                             void* target, int x, int y,
                             void (*put_pixel)(void*, int, int, std::uint8_t),
                             int width, int height,
                             const render_style& style) {
    const vector_glyph* glyph = vector_glyph_of(font, page, codepoint);
    if (!glyph) return;

    const auto& metrics = font.get_metrics();
    float scale = size / static_cast<float>(metrics.pixel_height);

    float thickness = 1.0f;
    if (style.is_bold()) {
        int bold_strength = style.bold_strength;
        if (bold_strength <= 0) {
            bold_strength = calc_bold_strength(size);
        }
        thickness = 1.0f + static_cast<float>(bold_strength);
    }

    float shear = style.is_italic() ? style.italic_shear : 0.0f;

    // Relative to the pen (see draw_line_aa); the shear pivots on the baseline, y = 0
    float pen_x = 0.0f;
    float pen_y = 0.0f;
    bool pen_down = true;

    for (const auto& cmd : glyph->strokes) {
        switch (cmd.type) {
            case stroke_type::MOVE_TO: {
                pen_x += static_cast<float>(cmd.dx) * scale;
                pen_y += static_cast<float>(cmd.dy) * scale;
                pen_down = true;
                break;
            }
            case stroke_type::LINE_TO: {
                float new_x = pen_x + static_cast<float>(cmd.dx) * scale;
                float new_y = pen_y + static_cast<float>(cmd.dy) * scale;
                if (pen_down) {
                    float x0 = shear != 0.0f ? apply_shear(pen_x, pen_y, 0.0f, shear) : pen_x;
                    float y0 = pen_y;
                    float x1 = shear != 0.0f ? apply_shear(new_x, new_y, 0.0f, shear) : new_x;
                    float y1 = new_y;

                    if (thickness > 1.0f) {
                        draw_line_thick(target, x, y, x0, y0, x1, y1, thickness,
                                        put_pixel, width, height);
                    } else {
                        draw_line_aa(target, x, y, x0, y0, x1, y1,
                                     put_pixel, width, height);
                    }
                }
                pen_x = new_x;
                pen_y = new_y;
                break;
            }
            case stroke_type::END:
                pen_down = false;
                break;
        }
    }
}

#if defined(ONYX_FONT_HAS_LOADER_TTF)
// A FreeType bitmap with its top-left at the pen plus its offset
void put_ttf_bitmap(const ft_glyph_bitmap& bitmap, void* target, int x, int y,
                    void (*put_pixel)(void*, int, int, std::uint8_t),
                    int width, int height) {
    const int glyph_x = x + bitmap.offset_x;
    const int glyph_y = y + bitmap.offset_y;

    for (int gy = 0; gy < bitmap.height; ++gy) {
        for (int gx = 0; gx < bitmap.width; ++gx) {
            std::uint8_t alpha = bitmap.bitmap[static_cast<std::size_t>(gy * bitmap.width + gx)];
            if (alpha > 0) {
                put_clipped(target, glyph_x + gx, glyph_y + gy, alpha, put_pixel, width, height);
            }
        }
    }
}

void rasterize_ttf(const freetype_font& rast, char32_t codepoint, float size,
                   void* target, int x, int y,
                   void (*put_pixel)(void*, int, int, std::uint8_t),
                   int width, int height) {
    if (!rast.is_valid()) return;

    if (auto bitmap = rast.rasterize(static_cast<std::uint32_t>(codepoint), size)) {
        put_ttf_bitmap(*bitmap, target, x, y, put_pixel, width, height);
    }
}

void rasterize_styled_ttf(const freetype_font& rast, char32_t codepoint, float size,
                          void* target, int x, int y,
                          void (*put_pixel)(void*, int, int, std::uint8_t),
                          int width, int height,
                          const render_style& style) {
    if (!rast.is_valid()) return;

    ft_render_style ft_style;
    ft_style.bold = style.is_bold();
    ft_style.italic = style.is_italic();
    ft_style.italic_skew = style.italic_shear;
    // The automatic strength is render_style's (as for vector fonts and text_rasterizer's measurements),
    // not FreeType's own
    ft_style.bold_strength = style.bold_strength > 0 ? style.bold_strength : calc_bold_strength(size);

    if (auto bitmap = rast.rasterize_styled(static_cast<std::uint32_t>(codepoint), size, ft_style)) {
        put_ttf_bitmap(*bitmap, target, x, y, put_pixel, width, height);
    }
}
#endif  // ONYX_FONT_HAS_LOADER_TTF

} // anonymous namespace

void font_source::rasterize_dispatch(char32_t codepoint, float size,
                                     void* target, int x, int y,
                                     void (*put_pixel)(void*, int, int, std::uint8_t),
                                     int width, int height) const {
    switch (m_impl->k) {
        case impl::kind::bitmap:
            rasterize_bitmap(*m_impl->bm, page(), codepoint, target, x, y, put_pixel, width, height);
            return;
        case impl::kind::vector:
            rasterize_vector(*m_impl->vec, page(), codepoint, size,
                             target, x, y, put_pixel, width, height);
            return;
        case impl::kind::ttf:
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            rasterize_ttf(*m_impl->rasterizer, codepoint, size,
                          target, x, y, put_pixel, width, height);
#endif
            return;
        case impl::kind::none:
            return;
    }
}

void font_source::rasterize_styled_dispatch(char32_t codepoint, float size,
                                            void* target, int x, int y,
                                            void (*put_pixel)(void*, int, int, std::uint8_t),
                                            int width, int height,
                                            const render_style& style) const {
    switch (m_impl->k) {
        case impl::kind::bitmap:
            // Bitmap fonts ignore styling.
            rasterize_bitmap(*m_impl->bm, page(), codepoint, target, x, y, put_pixel, width, height);
            return;
        case impl::kind::vector:
            if (style.needs_glyph_transform()) {
                rasterize_styled_vector(*m_impl->vec, page(), codepoint, size,
                                        target, x, y, put_pixel,
                                        width, height, style);
            } else {
                rasterize_vector(*m_impl->vec, page(), codepoint, size,
                                 target, x, y, put_pixel, width, height);
            }
            return;
        case impl::kind::ttf:
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            if (style.needs_glyph_transform()) {
                rasterize_styled_ttf(*m_impl->rasterizer, codepoint, size,
                                     target, x, y, put_pixel, width, height, style);
            } else {
                rasterize_ttf(*m_impl->rasterizer, codepoint, size,
                              target, x, y, put_pixel, width, height);
            }
#endif
            return;
        case impl::kind::none:
            return;
    }
}

} // namespace onyx_font
