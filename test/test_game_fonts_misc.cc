//
// Created by igor on 06/12/2026.
//
// Fonts of single games and tools, read from files laid out as Westwood Font Editor writes them.
//

#include <doctest/doctest.h>

#include <onyx_font/font_registry.hh>

#include "game_font_writers_misc.hh"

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

    int width_of(std::initializer_list<int> widths, std::size_t i) {
        return *(widths.begin() + static_cast<std::ptrdiff_t>(i % widths.size()));
    }

    void check_glyphs(const bitmap_font& font, char32_t first, const std::vector<symbol>& syms, int rows) {
        for (std::size_t i = 0; i < syms.size(); ++i) {
            check_glyph(font, first + static_cast<char32_t>(i), syms[i], rows);
        }
    }
}

TEST_SUITE("game fonts: single games and tools") {
    TEST_CASE("KORT: 96 glyphs from 0x20, each rising from the cell's bottom; empty rows below do not count") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 0x60; ++i) {
            const int rise = 4 + static_cast<int>(i % 7); // 4..10 of 10 rows
            auto s = confine(make_symbol(width_of({5, 9, 12, 16}, i), 10, 10 - rise, 1, static_cast<unsigned>(i)),
                             rise);
            syms.push_back(s);
        }
        const auto data = write_kort(syms, 2, 10);
        CHECK(detected(data) == "kort");
        const auto font = decoder("kort").load(data);
        CHECK(font.get_name() == "KORTFont");
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.get_metrics().pixel_height == 10); // the rows under each glyph's ink are empty
        check_glyphs(font, 0x20, syms, 20);

        // Ink below the cell makes it taller
        auto low = syms;
        low[5] = make_symbol(6, 10, 6, 1, 3); // rises 4, its ink down to row 16
        CHECK(decoder("kort").load(write_kort(low, 2, 10)).get_metrics().pixel_height == 16);

        auto wide = data;
        wide[2 + 3] = 17; // wider than rows of 2 bytes
        CHECK_FALSE(decoder("kort").sniff(wide));
        auto rising = data;
        rising[2 + 0x60 + 3] = 11;
        CHECK_FALSE(decoder("kort").sniff(rising));
        CHECK_FALSE(decoder("kort").sniff(std::vector<std::uint8_t>(data.begin(), data.end() - 1)));
    }

    TEST_CASE("ESI: glyphs from 0x21 in slots shifted round the data, XORed; the space; the baseline from the ink") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 0x50; ++i) {
            syms.push_back(make_symbol(width_of({4, 10, 7, 16}, i), 11, 0, 1, static_cast<unsigned>(i)));
        }
        for (const int shift : {1, 7}) {
            CAPTURE(shift);
            const auto data = write_esi(syms, 11, 2, shift, 9, 5);
            CHECK(detected(data) == "esi");
            const auto font = decoder("esi").load(data);
            CHECK(font.get_name() == "ESI Font");
            CHECK(font.get_first_char() == 0x20);
            CHECK(font.get_last_char() == 0x20 + 0x50);
            CHECK(font.get_metrics().pixel_height == 11);
            // Byte 0x0A (9 here) is no baseline: every glyph's ink ends on row 11
            CHECK(font.get_metrics().ascent == 11);
            CHECK(font.get_spacing(U' ').b_space == 5);
            check_glyphs(font, 0x21, syms, 11);
        }
        // No space width: 2/3 of the widest
        CHECK(decoder("esi").load(write_esi(syms, 11, 2, 1, 9, 0)).get_spacing(U' ').b_space == 10);

        const auto data = write_esi(syms, 11, 2, 1, 9, 5);
        CHECK_FALSE(decoder("esi").sniff(std::vector<std::uint8_t>(data.begin(), data.end() - 1)));
        auto unshifted = data;
        unshifted[2] = 0;
        CHECK_FALSE(decoder("esi").sniff(unshifted));
    }

    TEST_CASE("DotWriter: columns of 8 or 7 pixels in blocks; the header's height where it leaves no ink out") {
        for (const bool seven : {false, true}) {
            CAPTURE(seven);
            const int full = seven ? 14 : 16;
            const int usable = seven ? 12 : 13;
            std::vector<symbol> syms;
            for (std::size_t i = 0; i < 40; ++i) {
                syms.push_back(confine(make_symbol(width_of({6, 12, 9}, i), full, 0, 1, static_cast<unsigned>(i)),
                                       usable));
            }
            // Version 3 stores the rows below the usable height; with 7 bits it carries the high bit too
            const int below = full - usable;
            const auto data = write_dot_writer(syms, 12, 2, seven, seven ? (0x80 | below) : below, 3, 4);
            CHECK(detected(data) == "dot_writer");
            const auto font = decoder("dot_writer").load(data);
            CHECK(font.get_name() == "DotWriter font");
            CHECK(font.get_first_char() == 0x20);
            CHECK(font.get_last_char() == 0x20 + 40);
            CHECK(font.get_spacing(U' ').b_space == 4);
            CHECK(font.get_metrics().pixel_height == usable);
            check_glyphs(font, 0x21, syms, full);

            // Earlier versions store the height itself
            CHECK(decoder("dot_writer").load(write_dot_writer(syms, 12, 2, seven, usable, 2, 4)).get_metrics().pixel_height
                  == usable);
            // A height that would leave ink out is not taken
            auto deep = syms;
            deep[3] = make_symbol(12, full, 0, 1, 9);
            CHECK(decoder("dot_writer").load(write_dot_writer(deep, 12, 2, seven, usable, 2, 4)).get_metrics().pixel_height
                  == full);
        }
        const std::vector<symbol> one{make_symbol(5, 16, 0, 1, 1)};
        auto data = write_dot_writer(one, 5, 2, false, 0, 1, 3);
        CHECK(decoder("dot_writer").sniff(data));
        data[2] = 3; // 10 bytes a glyph are not columns of 3
        CHECK_FALSE(decoder("dot_writer").sniff(data));
    }

    TEST_CASE("Cent: 96 glyphs up to 8 wide from 0x20, each with its y offset, one pixel apart") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 0x60; ++i) {
            const int y = static_cast<int>(i % 3);
            syms.push_back(confine(make_symbol(width_of({3, 8, 5, 0}, i), 9, y, 1, static_cast<unsigned>(i)), 9 - y));
        }
        const auto data = write_cent(syms, 9);
        CHECK(detected(data) == "cent");
        const auto font = decoder("cent").load(data);
        CHECK(font.get_name() == "CentFont");
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.get_metrics().pixel_height == 9);
        // Centurion sets one pixel between characters
        CHECK(font.get_spacing(U' ').c_space == 1);
        CHECK(font.get_spacing(0x7F).c_space == 1);
        check_glyphs(font, 0x20, syms, 12);

        auto wide = data;
        wide[4] = 9;
        CHECK_FALSE(decoder("cent").sniff(wide));
        CHECK_FALSE(decoder("cent").sniff(std::vector<std::uint8_t>(0xC0, 0))); // no rows
    }

    TEST_CASE("KotB: 91 glyphs up to 8 wide from code 0, 6 rows") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 0x5B; ++i) {
            syms.push_back(make_symbol(width_of({4, 8, 6, 1}, i), 6, 0, 1, static_cast<unsigned>(i)));
        }
        const auto data = write_kotb(syms);
        CHECK(detected(data) == "kotb");
        const auto font = decoder("kotb").load(data);
        CHECK(font.get_name() == "KotBFont");
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 0x5A);
        CHECK(font.get_metrics().pixel_height == 6);
        check_glyphs(font, 0, syms, 6);

        auto wide = data;
        wide[0] = 9;
        CHECK_FALSE(decoder("kotb").sniff(wide));
    }

    TEST_CASE("Tran: 96 glyphs of 8x8 from 0x20, the leftmost pixel in the lowest bit; the padding not read") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 96; ++i) {
            syms.push_back(make_symbol(8, 8, 0, 1, static_cast<unsigned>(i)));
        }
        const auto data = write_tran(syms, 0xA5);
        CHECK(detected(data) == "tran");
        const auto font = decoder("tran").load(data);
        CHECK(font.get_name() == "TranFont");
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x7F);
        CHECK(font.glyph_count() == 96);
        CHECK_FALSE(font.has_glyph(0x80));
        check_glyphs(font, 0x20, syms, 8);

        auto other = data;
        other[1] = 0; // the signature is 00 11 00 03
        CHECK_FALSE(decoder("tran").sniff(other));
    }

    TEST_CASE("Jazz: Mode X planar glyphs for A-Z, 0-9 and %; the space 2/3 of the most common width") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 37; ++i) {
            syms.push_back(make_symbol(width_of({8, 12, 8}, i), 10 + static_cast<int>(i % 3), 0, 0xFD,
                                       static_cast<unsigned>(i), 0xFE));
        }
        const auto data = write_jazz(syms);
        CHECK(detected(data) == "jazz");
        const auto font = decoder("jazz").load(data);
        CHECK(font.get_name() == "JazzFnt");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_transparent() == 0xFE);
        CHECK(font.glyph_count() == 38);
        CHECK(font.get_metrics().pixel_height == 12);
        CHECK(font.get_spacing(U' ').b_space == 5); // 8 is the most common
        const std::string_view codes = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789%";
        for (std::size_t i = 0; i < codes.size(); ++i) {
            check_glyph(font, static_cast<char32_t>(codes[i]), syms[i], 12);
        }
        CHECK_FALSE(font.has_glyph(U'a'));

        // Widths as common as each other: the wider
        std::vector<symbol> tied;
        for (std::size_t i = 0; i < 6; ++i) {
            tied.push_back(make_symbol(i % 2 == 0 ? 8 : 12, 5, 0, 0xFD, static_cast<unsigned>(i), 0xFE));
        }
        CHECK(decoder("jazz").load(write_jazz(tied)).get_spacing(U' ').b_space == 8);

        // Fewer glyphs: the first codes of the table
        const auto few = decoder("jazz").load(write_jazz(std::vector<symbol>(syms.begin(), syms.begin() + 3)));
        CHECK(few.glyph_count() == 4);
        CHECK(few.has_glyph(U'C'));
        CHECK_FALSE(few.has_glyph(U'D'));

        auto reserved = data;
        reserved[2 + 6] = 1;
        CHECK_FALSE(decoder("jazz").sniff(reserved));
        auto too_many = write_jazz(std::vector<symbol>(38, syms[0]));
        CHECK_FALSE(decoder("jazz").sniff(too_many));
        CHECK_FALSE(decoder("jazz").sniff(std::vector<std::uint8_t>(data.begin(), data.end() - 1)));
        CHECK_FALSE(decoder("jazz").sniff(std::vector<std::uint8_t>{0, 0})); // no glyphs
    }

    TEST_CASE("JazzC: packed glyphs for the table's codes, cp437; missing entries; the space from the header, the baseline from the ink") {
        std::vector<std::optional<symbol>> entries(127);
        for (std::size_t i = 0; i < 116; ++i) {
            if (i % 9 != 4) {
                entries[i] = make_symbol(3 + static_cast<int>(i % 6), 7 + static_cast<int>(i % 4), 0, 200,
                                         static_cast<unsigned>(i));
            }
        }
        entries[118] = make_symbol(4, 4, 0, 200, 1); // a slot the table leaves unused
        const auto data = write_jazz_c(entries, 6, 8);
        CHECK(detected(data) == "jazz_c");
        const auto font = decoder("jazz_c").load(data);
        CHECK(font.get_name() == "JazzFntC");
        CHECK(font.get_charset() == charset::cp437);
        CHECK(font.get_metrics().pixel_height == 10);
        CHECK(font.get_spacing(U' ').b_space == 6);
        constexpr std::uint8_t table[] = {
            0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50,
            0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
            0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76,
            0x77, 0x78, 0x79, 0x7A, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x5B, 0x5D,
            0x3C, 0x3E, 0x81, 0x80, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D,
            0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x9A, 0x97, 0x98, 0x99, 0x9B, 0xA0, 0xA1,
            0xA2, 0xA3, 0xA4, 0xA5, 0x2C, 0x2E, 0x3F, 0x2D, 0x2B, 0x3D, 0x21, 0x23, 0x25, 0x26, 0x28, 0x29,
            0x3B, 0x3A, 0x27, 0x22};
        std::size_t present = 0;
        for (std::size_t i = 0; i < 116; ++i) {
            CAPTURE(i);
            if (entries[i]) {
                check_glyph(font, table[i], *entries[i], 10);
                ++present;
            } else {
                CHECK_FALSE(font.has_glyph(table[i]));
            }
        }
        CHECK(font.glyph_count() == present + 1);

        // The header's line height is not the baseline: that is the row most glyphs' ink ends on
        {
            const std::vector<std::optional<symbol>> lined{make_symbol(3, 5, 0, 200, 1), make_symbol(3, 5, 0, 200, 2),
                                                           make_symbol(3, 7, 0, 200, 3)};
            const auto metrics = decoder("jazz_c").load(write_jazz_c(lined, 6, 9)).get_metrics();
            CHECK(metrics.pixel_height == 7);
            CHECK(metrics.ascent == 5);
        }

        // The space's own glyph, where it has a size
        auto with_space = entries;
        with_space[126] = make_symbol(9, 2, 0, 200, 5);
        CHECK(decoder("jazz_c").load(write_jazz_c(with_space, 6, 8)).get_spacing(U' ').b_space == 9);
        // The data may end before the table
        const auto few = decoder("jazz_c").load(
            write_jazz_c(std::vector<std::optional<symbol>>(entries.begin(), entries.begin() + 10), 6, 0));
        CHECK(few.has_glyph(U'A'));
        CHECK_FALSE(few.has_glyph(U'K'));

        auto unsigned_data = data;
        unsigned_data[0] = 'd';
        CHECK_FALSE(decoder("jazz_c").sniff(unsigned_data));
        // The end code ends the data, whatever follows it
        {
            std::vector<std::uint8_t> early;
            for (const char c : std::string_view{"Digital Dimensions"}) {
                early.push_back(static_cast<std::uint8_t>(c));
            }
            // 'A': 2 x 1 unpacks to 6 bytes; the end code comes after the first
            early.insert(early.end(), {0x1A, 6, 0, 0, 0, 6, 0, 8, 0, 0x00, 0x02, 0x05, 0x00, 0x01, 0x00, 7, 7});
            CHECK_FALSE(decoder("jazz_c").sniff(early));
            early[0x17 + 4] = 0x01; // the same as a copy of 1: the whole glyph
            CHECK(decoder("jazz_c").sniff(early));
        }
        // An end code that repeats
        auto bad_end = write_jazz_c(std::vector<std::optional<symbol>>{make_symbol(2, 2, 0, 200, 1)}, 6, 0);
        bad_end[bad_end.size() - 2] = 0x80;
        CHECK_FALSE(decoder("jazz_c").sniff(bad_end));
    }

    TEST_CASE("Emo: PPP-packed images for codes 0-254, cut to their widths, equal ones stored once") {
        std::vector<std::optional<symbol>> by_code(0xFF);
        std::vector<symbol> images;
        for (int i = 0; i < 12; ++i) {
            images.push_back(make_symbol(17, 17, 0, 0xFE, static_cast<unsigned>(i)));
            images.back().pixels[5] = 0xFF; // the flag byte, as a pixel
        }
        for (std::size_t c = 0x21; c < 0x7F; ++c) {
            by_code[c] = resized(images[c % images.size()], 5 + static_cast<int>(c % 13), 17);
        }
        const auto data = write_emo(by_code, 7);
        CHECK(detected(data) == "emo");
        const auto font = decoder("emo").load(data);
        CHECK(font.get_name() == "EmoFnt (CGSP)");
        CHECK(font.get_bits_per_pixel() == 8);
        CHECK(font.get_first_char() == 0);
        CHECK(font.get_last_char() == 0xFE);
        CHECK(font.get_metrics().pixel_height == 17);
        CHECK(font.get_spacing(U' ').b_space == 7);
        CHECK(font.get_spacing(U'\x10').b_space == 0);
        for (std::size_t c = 0x21; c < 0x7F; ++c) {
            check_glyph(font, static_cast<char32_t>(c), *by_code[c], 17);
        }

        auto wide = by_code;
        wide[0x41] = images[0]; // 17 wide: fine
        CHECK(decoder("emo").sniff(write_emo(wide, 7)));
        auto unpacked_wide = std::vector<std::uint8_t>(0x200 + 17 * 17, 0);
        unpacked_wide[0x100 + 0x41] = 18;
        CHECK_FALSE(decoder("emo").sniff(ppp_rle_encode(unpacked_wide)));
        auto missing = std::vector<std::uint8_t>(0x200 + 17 * 17, 0);
        missing[0x41] = 1; // image 1 of 1
        missing[0x100 + 0x41] = 5;
        CHECK_FALSE(decoder("emo").sniff(ppp_rle_encode(missing)));
        CHECK_FALSE(decoder("emo").sniff(std::vector<std::uint8_t>{0x01, 0xFF, 0x00})); // a repeat cut short

        // Few glyphs: runs longer than a byte can count
        std::vector<std::optional<symbol>> sparse(0xFF);
        sparse[0xF0] = resized(images[1], 9, 17);
        const auto sparse_font = decoder("emo").load(write_emo(sparse, 3));
        check_glyph(sparse_font, 0xF0, *sparse[0xF0], 17);
        CHECK(sparse_font.get_spacing(U' ').b_space == 3);
    }

    TEST_CASE("Mythos: 8-bit glyphs from 0x21, raw, flag RLE or collapsed transparency; the space 4 wide, one pixel apart") {
        std::vector<symbol> syms;
        for (std::size_t i = 0; i < 60; ++i) {
            auto s = make_symbol(3 + static_cast<int>(i % 9), 4 + static_cast<int>(i % 5), static_cast<int>(i % 3),
                                 0xFE, static_cast<unsigned>(i), 0xFF);
            // Runs, so the packings have something to pack
            for (int x = 0; x < s.width; ++x) {
                s.pixels[static_cast<std::size_t>(x)] = 0xFF;
            }
            syms.push_back(s);
        }
        const std::vector<mythos_packing> packings{mythos_packing::none, mythos_packing::flag_rle,
                                                   mythos_packing::collapsed};
        const auto data = write_mythos(syms, packings);
        CHECK(detected(data) == "mythos");
        const auto font = decoder("mythos").load(data);
        CHECK(font.get_name() == "MythFont");
        CHECK(font.get_transparent() == 0xFF);
        CHECK(font.get_first_char() == 0x20);
        CHECK(font.get_last_char() == 0x20 + 60);
        CHECK(font.get_spacing(U' ').b_space == 4);
        // Sherlock Holmes sets one pixel between characters: a space advances 5
        CHECK(font.get_spacing(U' ').c_space == 1);
        CHECK(font.get_spacing(0x21).c_space == 1);
        CHECK(font.get_metrics().pixel_height == 10); // 8 rows 2 down
        check_glyphs(font, 0x21, syms, 10);

        for (const auto packing : packings) {
            CAPTURE(static_cast<int>(packing));
            const auto one = decoder("mythos").load(write_mythos({syms[7]}, {packing}));
            check_glyph(one, 0x21, syms[7], 10);
        }

        auto trailing = data;
        trailing.push_back(0);
        CHECK_FALSE(decoder("mythos").sniff(trailing));
        auto unknown = data;
        unknown[5] = 2;
        CHECK_FALSE(decoder("mythos").sniff(unknown));
    }
}
