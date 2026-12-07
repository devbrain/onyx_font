//
// Created by igor on 06/12/2026.
//
// Westwood Studios and Dune 2000 fonts, read from files laid out as Westwood Font Editor writes them
// (Nox's with ranges of codes as opennox-lib writes them).
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>
#include <onyx_font/text/font_source.hh>
#include <onyx_font/text/raster_target.hh>

#include "game_font_writers.hh"

#include <algorithm>
#include <string_view>
#include <utility>

using namespace onyx_font;
using namespace onyx_font::test::game;

namespace {
    const bitmap_font_decoder& decoder(std::string_view name) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(name);
        REQUIRE(dec != nullptr);
        return *dec;
    }

    std::string_view detected(const std::vector<std::uint8_t>& data) {
        const auto* dec = font_registry::instance().find_bitmap_decoder(data);
        return dec ? dec->name() : std::string_view{"none"};
    }

    // n symbols of the given widths (cycled), heights and offsets, values 1..top
    std::vector<symbol> symbols(std::size_t n, unsigned top, std::initializer_list<int> widths, int height,
                                int y_offset = 0) {
        std::vector<symbol> out;
        std::size_t i = 0;
        for (; out.size() < n; ++i) {
            const int w = *(widths.begin() + static_cast<std::ptrdiff_t>(i % widths.size()));
            out.push_back(make_symbol(w, height, y_offset, top, static_cast<unsigned>(i)));
        }
        return out;
    }
}

TEST_SUITE("game fonts: Westwood") {
    TEST_CASE("WWFont v1: 128 glyphs of 8x8; the file size is all it has, so it loads by name only") {
        const auto syms = symbols(128, 1, {8}, 8);
        const auto data = write_ww_v1(syms);
        const auto& dec = decoder("ww_v1");
        CHECK(dec.sniff(data));
        CHECK_FALSE(dec.auto_detect());
        CHECK(detected(data) != "ww_v1");

        const auto font = dec.load(data);
        CHECK(font.get_name() == "WWFont v1");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 127);
        CHECK(font.get_metrics().pixel_height == 8);
        for (char32_t c = 0; c < 128; ++c) {
            check_glyph(font, c, syms[c], 8);
        }
        CHECK_FALSE(dec.sniff(std::vector<std::uint8_t>(0x3FF, 0)));
    }

    TEST_CASE("WWFont v2: 128 glyphs of one size at their offsets, equal ones sharing") {
        auto syms = symbols(128, 1, {6}, 9);
        syms[66] = syms[65]; // 'B' stored once, at 'A''s offset
        for (const bool optimise : {false, true}) {
            CAPTURE(optimise);
            const auto data = write_ww_v2(syms, 6, 9, optimise);
            CHECK(detected(data) == "ww_v2");
            const auto font = decoder("ww_v2").load(data);
            CHECK(font.get_name() == "WWFont v2");
            CHECK(font.get_last_char() == 127);
            CHECK(font.get_metrics().pixel_height == 9);
            for (char32_t c = 0; c < 128; ++c) {
                check_glyph(font, c, syms[c], 9);
            }
        }
    }

    TEST_CASE("WWFont v3: 4-bit glyphs, each with its width, height and offset from the top") {
        auto syms = symbols(96, 15, {3, 7, 5, 0, 9}, 8);
        // Ink starting lower: the writer turns the clear rows into the glyph's offset
        for (std::size_t i = 0; i < syms.size(); i += 4) {
            for (int x = 0; x < syms[i].width; ++x) {
                syms[i].pixels[static_cast<std::size_t>(x)] = 0;
                syms[i].pixels[static_cast<std::size_t>(syms[i].width + x)] = 0;
            }
        }
        syms[40] = syms[41];
        const auto data = write_ww_v3v4(syms, 11, 9, false);
        CHECK(detected(data) == "ww_v3");
        CHECK_FALSE(decoder("ww_v4").sniff(data));

        const auto font = decoder("ww_v3").load(data);
        CHECK(font.get_name() == "WWFont v3");
        CHECK(font.get_bits_per_pixel() == 4);
        CHECK(font.get_transparent() == 0);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 95);
        CHECK(font.get_metrics().pixel_height == 11);
        CHECK(font.get_glyph(0).height() == 8); // two clear rows above six of ink
        for (char32_t c = 0; c < 96; ++c) {
            check_glyph(font, c, syms[c], 11);
        }
        // Every glyph's ink ends on row 8: the baseline
        CHECK(font.get_metrics().ascent == 8);
    }

    TEST_CASE("WWFont v4: the same layout with 8-bit glyphs, offsets from the data block") {
        auto syms = symbols(256, 255, {4, 6, 2}, 10, 1);
        syms[3] = syms[2];
        const auto data = write_ww_v3v4(syms, 12, 6, true);
        CHECK(detected(data) == "ww_v4");
        CHECK_FALSE(decoder("ww_v3").sniff(data));

        const auto font = decoder("ww_v4").load(data);
        CHECK(font.get_name() == "WWFont v4");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_last_char() == 255);
        CHECK(font.get_metrics().pixel_height == 12);
        for (char32_t c = 0; c < 256; ++c) {
            check_glyph(font, c, syms[c], 12);
        }
        CHECK(font.get_metrics().ascent == 11);
    }

    TEST_CASE("WWFont v4 does not check the size in its header (Tiberian Sun's are stale) but refuses glyphs past the end") {
        const auto syms = symbols(16, 255, {4, 3}, 6);
        const auto data = write_ww_v3v4(syms, 6, 4, true);

        // Tiberian Sun: another file's size, an older font's bytes after the glyphs
        for (const unsigned size : {9798U, 40U}) {
            CAPTURE(size);
            auto stale = data;
            put_u16(stale, 0, size);
            stale.insert(stale.end(), 300, 0x5A);
            CHECK(detected(stale) == "ww_v4");
            const auto font = decoder("ww_v4").load(stale);
            CHECK(font.get_last_char() == 15);
            for (char32_t c = 0; c < 16; ++c) {
                check_glyph(font, c, syms[c], 6);
            }
        }

        auto cut = data;
        cut.pop_back(); // the last glyph's last pixel
        CHECK_FALSE(decoder("ww_v4").sniff(cut));
        CHECK_THROWS((void)decoder("ww_v4").load(cut));
    }

    TEST_CASE("WWFont v3 refuses a size that is not the file's, a glyph taller than the font, a short file") {
        const auto syms = symbols(16, 15, {4}, 6);
        auto data = write_ww_v3v4(syms, 6, 4, false);
        CHECK(decoder("ww_v3").sniff(data));

        auto wrong_size = data;
        wrong_size.push_back(0);
        CHECK_FALSE(decoder("ww_v3").sniff(wrong_size));

        auto too_tall = data;
        too_tall[0x12] = 5; // the font is 5 rows, its glyphs 6
        CHECK_FALSE(decoder("ww_v3").sniff(too_tall));
        CHECK_THROWS((void)decoder("ww_v3").load(too_tall));

        auto unknown = data;
        unknown[2] = 1;
        CHECK_FALSE(decoder("ww_v3").sniff(unknown));

        CHECK_FALSE(decoder("ww_v3").sniff(std::vector<std::uint8_t>(data.begin(), data.begin() + 0x10)));
    }

    TEST_CASE("WW BitFont: 1-bit glyphs for a range of codes, the font's height, one pixel apart") {
        for (const bool nox : {false, true}) {
            CAPTURE(nox);
            std::vector<symbol> syms(0x20); // codes below the range: no glyphs
            for (auto& s : symbols(0x5F, 1, {5, 3, 8, 11}, 12)) {
                syms.push_back(s);
            }
            const auto data = write_bitfont(syms, 12, nox);
            CHECK(detected(data) == (nox ? "ww_bitfont_nox" : "ww_bitfont"));
            const auto font = decoder(nox ? "ww_bitfont_nox" : "ww_bitfont").load(data);
            CHECK(font.get_name() == (nox ? "WW BitFont (NoX)" : "WW BitFont (RA2)"));
            CHECK(font.get_first_char() == 0x20);
            CHECK(font.get_last_char() == 0x7E);
            CHECK(font.get_metrics().pixel_height == 12);
            CHECK(font.get_spacing(U'A').c_space == 1);
            CHECK_FALSE(font.has_glyph(0x1F));
            for (char32_t c = 0x20; c <= 0x7E; ++c) {
                check_glyph(font, c, syms[c], 12);
                CHECK(font.get_glyph(c).height() == 12);
            }
        }
    }

    TEST_CASE("WW BitFont rows shorter than the font are padded to its height") {
        // Ink in the top 4 rows only: the file stores 4 rows a glyph; the glyphs are 9 high again
        std::vector<symbol> syms;
        for (auto s : symbols(3, 1, {6}, 9)) {
            std::fill(s.pixels.begin() + 4 * 6, s.pixels.end(), std::uint8_t{0});
            syms.push_back(s);
        }
        const auto data = write_bitfont(syms, 9, false);
        const auto font = decoder("ww_bitfont").load(data);
        CHECK(font.get_metrics().pixel_height == 9);
        for (char32_t c = 0; c < 3; ++c) {
            check_glyph(font, c, syms[c], 9);
            CHECK(font.get_glyph(c).height() == 9);
        }
    }

    TEST_CASE("WW BitFont needs its signature") {
        std::vector<symbol> syms = symbols(4, 1, {5}, 7);
        auto data = write_bitfont(syms, 7, false);
        data[0] = 'f'; // "foNt" is not "FoNt"
        CHECK_FALSE(decoder("ww_bitfont").sniff(data));
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(data));
        CHECK(detected(data) == "none");
    }

    TEST_CASE("WW BitFont (NoX): codes in ranges, each from its first glyph; none between them, the first range's in two") {
        // 11 glyphs, as many as the ranges have codes:
        //   'A'-'C' from glyph 4; '0'-'3' from glyph 0; 'C'-'D' from glyph 2 ('C' is the first range's,
        //   'D' shares '3''s glyph); U+0401-U+0402 from glyph 7. Glyphs 9 and 10 show no code.
        const auto syms = symbols(11, 1, {5, 3, 8, 11, 6, 2}, 10);
        const std::vector<nox_range> ranges{{4, 'A', 'C'}, {0, '0', '3'}, {2, 'C', 'D'}, {7, 0x401, 0x402}};
        const auto data = write_nox(ranges, syms, 10, false);
        CHECK(detected(data) == "ww_bitfont_nox");
        const auto font = decoder("ww_bitfont_nox").load(data);
        CHECK(font.get_name() == "WW BitFont (NoX)");
        CHECK(font.get_charset() == charset::unicode);
        CHECK(font.get_first_char() == U'0');
        CHECK(font.get_last_char() == 0x402);
        CHECK(font.get_codes().size() == 10);
        CHECK(font.glyph_count() == 9); // 0-8: glyphs shown by a code, once each
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_spacing(U'A').c_space == 1);
        for (char32_t c = U'0'; c <= U'3'; ++c) {
            check_glyph(font, c, syms[c - U'0'], 10);
        }
        for (char32_t c = U'A'; c <= U'C'; ++c) {
            check_glyph(font, c, syms[4 + (c - U'A')], 10);
        }
        check_glyph(font, U'D', syms[3], 10);
        check_glyph(font, 0x401, syms[7], 10);
        check_glyph(font, 0x402, syms[8], 10);
        CHECK_FALSE(font.has_glyph(U'4'));
        CHECK_FALSE(font.has_glyph(U'@'));
        CHECK_FALSE(font.has_glyph(U'E'));

        // One range from glyph 0, as in Nox's own fonts: glyph i shows code first + i
        const auto one = decoder("ww_bitfont_nox").load(write_nox({{0, 0x20, 0x2A}}, syms, 10, false));
        CHECK(one.get_charset() == charset::latin1);
        CHECK(one.get_first_char() == 0x20);
        CHECK(one.get_last_char() == 0x2A);
        CHECK(one.glyph_count() == 11);
        for (char32_t c = 0x20; c <= 0x2A; ++c) {
            check_glyph(one, c, syms[c - 0x20], 10);
        }
    }

    TEST_CASE("WW BitFont (NoX) refuses no ranges, a range ending before it starts, and glyphs past the file's") {
        const auto syms = symbols(4, 1, {5, 3}, 7);
        const auto good = write_nox({{0, 'a', 'b'}, {2, 'x', 'y'}}, syms, 7, false);
        CHECK(decoder("ww_bitfont_nox").sniff(good));

        auto none = write_nox({}, {}, 7, false);
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(none));

        auto backwards = good;
        backwards[0x1C + 4] = 'c'; // 'c'-'b'
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(backwards));

        auto past = good;
        past[0x1C + 8] = 3; // 'x'-'y' from glyph 3: glyph 4 is not in the file's 4
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(past));

        auto ranges = good;
        ranges[0x14] = 0xFF; // 255 ranges
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(ranges));

        auto cut = good;
        cut.pop_back();
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(cut));
        CHECK_THROWS((void)decoder("ww_bitfont_nox").load(cut));
    }

    TEST_CASE("WW BitFont (NoX, short header): 76 bytes, 8 range slots; detected only holding its glyphs and nothing else") {
        const auto digits = symbols(10, 1, {5, 3}, 6);
        const auto data = write_nox({{0, '0', '9'}}, digits, 6, true);
        CHECK(data.size() == 76 + 10 * (1 + 6));
        CHECK(detected(data) == "ww_bitfont_nox_short");
        const auto font = decoder("ww_bitfont_nox_short").load(data);
        CHECK(font.get_name() == "WW BitFont (NoX, short header)");
        CHECK(font.get_bits_per_pixel() == 1);
        CHECK(font.get_first_char() == U'0');
        CHECK(font.get_last_char() == U'9');
        CHECK(font.glyph_count() == 10);
        CHECK(font.get_metrics().pixel_height == 6);
        CHECK(font.get_spacing(U'5').c_space == 1);
        for (char32_t c = U'0'; c <= U'9'; ++c) {
            check_glyph(font, c, digits[c - U'0'], 6);
        }

        // Ranges as in the "tNoF" header, up to 8
        const auto two = decoder("ww_bitfont_nox_short").load(write_nox({{5, 'a', 'e'}, {0, '0', '4'}}, digits, 6, true));
        CHECK(two.get_codes().size() == 10);
        check_glyph(two, U'a', digits[5], 6);
        check_glyph(two, U'4', digits[4], 6);
        CHECK_FALSE(two.has_glyph(U'5'));
        std::vector<nox_range> eight(8, {0, '0', '0'});
        CHECK(decoder("ww_bitfont_nox_short").sniff(write_nox(eight, symbols(8, 1, {4}, 6), 6, true)));

        auto longer = data;
        longer.push_back(0);
        CHECK_FALSE(decoder("ww_bitfont_nox_short").sniff(longer));
        auto shorter = data;
        shorter.pop_back();
        CHECK_FALSE(decoder("ww_bitfont_nox_short").sniff(shorter));
        auto nine = data;
        nine[6] = 9;
        CHECK_FALSE(decoder("ww_bitfont_nox_short").sniff(nine));
        auto zero = data;
        zero[6] = 0;
        CHECK_FALSE(decoder("ww_bitfont_nox_short").sniff(zero));
        auto entry = data;
        entry[0x48] = 8; // 1-byte rows, 6 of them, take 7 with the width
        CHECK_FALSE(decoder("ww_bitfont_nox_short").sniff(entry));
        CHECK_FALSE(decoder("ww_bitfont_nox").sniff(data));
    }

    TEST_CASE("WW Unicode BitFont: a glyph for each code point the table maps, equal glyphs stored once") {
        std::vector<std::optional<symbol>> by_cp(0x10000);
        const auto latin = symbols(0x5F, 1, {4, 7, 6}, 13);
        for (char32_t c = 0x20; c <= 0x7E; ++c) {
            by_cp[c] = latin[c - 0x20];
        }
        const auto ideograph = make_symbol(12, 13, 0, 1, 7);
        by_cp[0x4E00] = ideograph;
        by_cp[0x4E8C] = ideograph;      // the same picture: one entry
        by_cp[0xFFFF] = latin[3];       // and the same as a Latin one
        const auto data = write_bitfont_unicode(by_cp, 14);
        CHECK(detected(data) == "ww_bitfont_unicode");

        const auto font = decoder("ww_bitfont_unicode").load(data);
        CHECK(font.get_name() == "WW BitFont (Unicode)");
        CHECK(font.get_charset() == charset::unicode);
        // Equal pictures are stored once
        std::vector<std::pair<int, std::vector<std::uint8_t>>> unique;
        for (const auto& sym : by_cp) {
            if (sym && std::find(unique.begin(), unique.end(), std::pair{sym->width, sym->pixels}) == unique.end()) {
                unique.emplace_back(sym->width, sym->pixels);
            }
        }
        CHECK(font.glyph_count() == unique.size());
        CHECK(font.get_codes().size() == 0x5F + 3);
        CHECK(font.get_metrics().pixel_height == 14);
        CHECK(font.get_default_char() == U'?');
        CHECK(font.find_glyph(0x4E00) == font.find_glyph(0x4E8C));
        CHECK(font.find_glyph(0xFFFF) == font.find_glyph(0x23));
        CHECK_FALSE(font.has_glyph(0x4E01));
        CHECK_FALSE(font.has_glyph(0x1F));
        for (char32_t c = 0x20; c <= 0x7E; ++c) {
            check_glyph(font, c, *by_cp[c], 14);
        }
        check_glyph(font, 0x4E00, ideograph, 14);
        check_glyph(font, 0xFFFF, latin[3], 14);

        // Drawn by code point
        auto source = font_source::from_bitmap(font);
        CHECK(source.has_glyph(U'\u4E8C'));
        std::vector<std::uint8_t> pixels(16 * 16, 0);
        grayscale_target target(pixels.data(), 16, 16);
        source.rasterize_glyph(U'\u4E8C', 14.0f, target, 0, static_cast<int>(font.get_metrics().ascent));
        CHECK(std::count(pixels.begin(), pixels.end(), 255) > 0);
    }

    TEST_CASE("WW Unicode BitFont refuses a table pointing past its glyphs") {
        std::vector<std::optional<symbol>> by_cp(0x10000);
        by_cp[U'A'] = make_symbol(5, 6, 0, 1, 1);
        auto data = write_bitfont_unicode(by_cp, 6);
        CHECK(decoder("ww_bitfont_unicode").sniff(data));
        put_u16(data, 0x1C + 2 * 0x42, 2); // 'B' shows entry 2 of 1
        CHECK_FALSE(decoder("ww_bitfont_unicode").sniff(data));
        CHECK_THROWS((void)decoder("ww_bitfont_unicode").load(data));
    }

    TEST_CASE("IG D2K: 8-bit glyphs from code 0x21 round to 0x1F, the space a width, a gap from the header") {
        auto syms = symbols(256, 255, {5, 8, 2, 0}, 11);
        syms[0x20] = symbol{7, 0, 0, {}};
        syms[0x00] = symbol{3, 0, 0, {}}; // a width, no pixels
        const auto data = write_d2k(syms, 11, 2);
        CHECK(detected(data) == "d2k");

        const auto font = decoder("d2k").load(data);
        CHECK(font.get_name() == "IG D2K");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 255);
        CHECK(font.get_metrics().pixel_height == 11);
        CHECK(font.get_spacing(U' ').b_space == 7);
        CHECK(font.get_spacing(U'A').c_space == 2);
        for (char32_t c = 0; c < 256; ++c) {
            check_glyph(font, c, syms[c], 11);
        }
    }

    TEST_CASE("IG D2K refuses a glyph running past the end") {
        const auto syms = symbols(256, 255, {4}, 5);
        auto data = write_d2k(syms, 5, 1);
        CHECK(decoder("d2k").sniff(data));
        data.resize(data.size() - 8 - 10); // the space's entry, and half of 0x1F's pixels
        CHECK_FALSE(decoder("d2k").sniff(data));
        CHECK_THROWS((void)decoder("d2k").load(data));
    }

    TEST_CASE("the baseline is the row where most glyphs' ink ends; inkless glyphs do not vote") {
        std::vector<symbol> syms;
        for (int i = 0; i < 5; ++i) {
            syms.push_back(make_symbol(4, 7, 2, 15, static_cast<unsigned>(i))); // ink ends on row 9
        }
        for (int i = 0; i < 3; ++i) {
            syms.push_back(make_symbol(4, 10, 2, 15, static_cast<unsigned>(i))); // descenders: row 12
        }
        for (int i = 0; i < 8; ++i) {
            symbol blank;
            blank.width = 4;
            blank.height = 3;
            blank.pixels.assign(12, 0); // no ink
            syms.push_back(blank);
        }
        const auto font = decoder("ww_v3").load(write_ww_v3v4(syms, 12, 4, false));
        CHECK(font.get_metrics().ascent == 9);
        CHECK(font.get_metrics().pixel_height == 12);
    }

    TEST_CASE("equal glyphs vote once for the baseline: copies of one filler do not outvote the letters") {
        std::vector<symbol> syms;
        for (int i = 0; i < 5; ++i) {
            syms.push_back(make_symbol(4, 7, 2, 15, static_cast<unsigned>(i))); // ink ends on row 9
        }
        for (int i = 0; i < 8; ++i) {
            syms.push_back(make_symbol(2, 1, 0, 15, 7)); // the same filler, ink on row 0
        }
        const auto font = decoder("ww_v3").load(write_ww_v3v4(syms, 12, 4, false));
        CHECK(font.get_metrics().ascent == 9);
    }

    TEST_CASE("the baseline is where the digits' and lowercase letters' ink ends, when they agree") {
        // 0x00-0x7F: the reference glyphs (0-9 and the lowercase letters without descenders) end
        // on row 8; the other 98, far more, on row 10. 8-bit glyphs, so no two are equal.
        const std::u32string_view reference = U"0123456789abcdehiklmnorstuvwxz";
        const auto font_with = [&](auto reference_bottom) {
            std::vector<symbol> syms;
            for (char32_t c = 0; c < 0x80; ++c) {
                const int bottom = reference.find(c) != std::u32string_view::npos ? reference_bottom(c) : 10;
                syms.push_back(make_symbol(4, bottom - 2, 2, 255, static_cast<unsigned>(c)));
            }
            return decoder("ww_v4").load(write_ww_v3v4(syms, 12, 4, true));
        };
        CHECK(font_with([](char32_t) { return 8; }).get_metrics().ascent == 8);

        // Two-thirds must agree: 20 of 30 do
        CHECK(font_with([](char32_t c) { return c >= U'a' ? 8 : 12; }).get_metrics().ascent == 8);
        // Under two-thirds: every glyph votes
        CHECK(font_with([](char32_t c) { return c >= U'a' && c < U'o' ? 8 : 12; }).get_metrics().ascent == 10);
    }

    TEST_CASE("multi-bit game glyphs draw every non-transparent index as ink") {
        auto syms = symbols(4, 15, {3}, 4);
        syms[1].pixels = {0, 7, 0, 15, 0, 1, 0, 0, 0, 2, 2, 2};
        const auto font = decoder("ww_v3").load(write_ww_v3v4(syms, 4, 3, false));
        auto source = font_source::from_bitmap(font);
        std::vector<std::uint8_t> pixels(3 * 4, 0);
        grayscale_target target(pixels.data(), 3, 4);
        source.rasterize_glyph(U'\u0001', 4.0f, target, 0, static_cast<int>(font.get_metrics().ascent));
        CHECK(pixels == std::vector<std::uint8_t>{0, 255, 0, 255, 0, 255, 0, 0, 0, 255, 255, 255});
    }
}
