# Game Fonts

onyx_font reads 27 bitmap font formats of DOS and Windows games and tools. The loaders are ported
from Nyerguds' [Westwood Font Editor](http://nyerguds.arsaneus-design.com/project_stuff/2016/WWFontEditor/)
1.15 (C#, WTFPL). Nox's fonts are read as Nox reads them, after OpenNox's decoder
([opennox-lib](https://github.com/noxworld-dev/opennox-lib), MIT), including the short header the
editor does not read. The fonts of four DOS graphics libraries the editor does not read either,
XLIB, GrafX, the SPX Library and Pix2, are read as those libraries draw them. Each format is a
`bitmap_font_decoder` in the `font_registry`; GrafX's vector fonts load with a
`vector_font_decoder` of the same name, "gscharset".

```cpp
#include <onyx_font/font_registry.hh>

auto& registry = onyx_font::font_registry::instance();

// Detected from the data
if (const auto* decoder = registry.find_bitmap_decoder(file_data)) {
    onyx_font::bitmap_font font = decoder->load(file_data, 0);
}

// By name: needed for formats detection skips (auto_detect() == false)
onyx_font::bitmap_font font = registry.find_bitmap_decoder("ww_v1")->load(file_data, 0);
```

Each file holds one font. Game fonts carry no name of their own, so a font takes its format's
name ("WWFont v3", "DYN v4", ...).

## Formats

The table lists formats in detection order: signatures first, then sizes stored in the header,
then weaker checks. A file goes to the first format that accepts it, after onyx_font's own
formats (Windows, GEM, BGI). The **Bits** column gives bits per pixel.

| Decoder | Font name | Extensions | Bits | Games |
|---------|-----------|------------|------|-------|
| `jazz_c` | JazzFntC | .0fn | 8 | Jazz Jackrabbit (packed) |
| `dyn_v3` | DYN v3 | .fnt | 1 | Die Hard, MechWarrior, A-10 Tank Killer, F-14 Tomcat, Ghostbusters II, Rise of the Dragon, ... |
| `dyn_v4` | DYN v4 | .fnt | 1 | Red Baron, Rise of the Dragon, Heart of China, Willy Beamish, Betrayal at Krondor, The Incredible Machine, ... |
| `dyn_v5` | DYN v5 | .fnt | 8 | Betrayal at Krondor, Front Page Sports Football |
| `dyn_v6` | DYN v6 | .fon | 1, 8 | Front Page Sports Football Pro |
| `ww_bitfont` | WW BitFont (RA2) | .fnt | 1 | Command & Conquer: Red Alert 2 |
| `ww_bitfont_nox` | WW BitFont (NoX) | .fnt | 1 | Nox |
| `ww_bitfont_unicode` | WW BitFont (Unicode) | .fnt | 1 | Command & Conquer: Red Alert 2 |
| `ww_v4` | WWFont v4 | .fnt | 8 | Command & Conquer: Tiberian Sun |
| `ww_v3` | WWFont v3 | .fnt | 4 | Dune II, Command & Conquer, Red Alert, Kyrandia 2 and 3, Lands of Lore |
| `ww_v2` | WWFont v2 | .fnt | 1 | Eye of the Beholder I-III, BattleTech: The Crescent Hawk's Revenge |
| `d2k` | IG D2K | .fnt | 8 | Dune 2000 |
| `kort` | KORTFont | .fnt | 1 | King Arthur's Knights of the Round Table |
| `esi` | ESI Font | .esi, .sms | 1 | Empire: Wargame of the Century, Jeopardy!, Family Feud, Tracon, ... |
| `dot_writer` | DotWriter font | .pr, .pri | 1 | DotWriter printer fonts |
| `jazz` | JazzFnt | .000 | 8 | Jazz Jackrabbit |
| `emo` | EmoFnt (CGSP) | .ppp | 8 | Cover Girl Strip Poker |
| `dyn_sq5` | DYN SQ5 | .fon | 1 | Space Quest V |
| `cent` | CentFont | .fnt | 1 | Centurion: Defender of Rome |
| `dyn_v2` | DYN v2 | .fnt | 1 | Abrams Battle Tank, The Train: Escape to Normandy |
| `dyn_v1b` | DYN v1b | .f16, .dat | 1 | Pete Rose Pennant Fever, Skyfox II, Arctic Fox |
| `dyn_v1a` | DYN v1a | .f4 | 1 | Pete Rose Pennant Fever |
| `mythos` | MythFont | .vgs | 8 | The Lost Files of Sherlock Holmes, Bodyworks Voyager |
| `kotb` | KotBFont | .fnt | 1 | Kings of the Beach |
| `tran` | TranFont | .gda | 1 | Transylvania I and II |
| `ww_bitfont_nox_short` | WW BitFont (NoX, short header) | .fnt | 1 | Nox (number.fnt) |
| `ww_v1` | WWFont v1 | .fnt | 1 | Wargame Construction Set, DragonStrike, A Nightmare on Elm Street |
| `xlib` | XLIB font | .fnt | 1 | Programs drawing with XLIB; its nine fonts are built in (`xlib_font.hh`) |
| `gscharset` | GrafX font | .chs | 1, 8 | Programs drawing with GrafX; its 24 fonts are built in (`grafx_font.hh`) |
| `spx_sfn` | SPX font | .sfn | 8 | Programs drawing with the SPX Library; its demo's seven fonts are built in (`spx_font.hh`) |
| `pix2` | Pix2 font | .fnt | 1, 8 | Programs drawing with Pix2; its font is built in (`pix2_font.hh`) |

`ww_v1` is a 1,024-byte file with nothing else to check, so detection skips it and it loads by
name only. Nox's short header has no signature: it is detected last, and only when the file holds
exactly its glyphs. XLIB, SPX and Pix2 fonts have only their sizes to check too, so they load by
name only. A GrafX font starts with its signature, 'GSCharset>>', and is detected first.

Packings: Dynamix v4/v5 use Dynamix RLE or LZW; JazzFntC uses Jazz RLE; EmoFnt uses PPP RLE;
MythFont uses flag RLE or collapsed transparency. A packed stream must unpack to exactly the size
its format names. Otherwise, or if a code makes no sense, the file is refused.

## Glyphs

- **Depth.** Glyphs keep their palette indices at the format's depth. `bitmap_view::value()`
  reads an index and `pixel()` tells whether it is not the transparent one. Index 0 is
  transparent, except in JazzFnt (0xFE) and MythFont (0xFF). `font_source` draws every
  non-transparent index as ink.
- **Codes.** Most formats cover a range of codes. Some map their codes instead
  (`bitmap_font::get_codes()`):
  - WW BitFont (Unicode) maps code points to shared glyphs;
  - JazzFnt and JazzFntC map a table of letters, digits and signs;
  - Nox's fonts give their codes in ranges, each shown by the glyphs from one it names. Ranges
    that leave gaps between codes or share glyphs make a map, and a code in two ranges shows the
    first range's glyph. Nox's own fonts have one range from the first glyph.
- **Spaces.** Formats that store no space glyph get a blank one, the way the editor makes it
  (D2K, ESI, DotWriter, JazzFnt, JazzFntC, EmoFnt, MythFont).

## Metrics

- **Cell.** A glyph's offset from the top of the cell becomes transparent rows above it. The
  cell is the font's height, and ink below it makes it taller. Rows a glyph stores below its ink
  do not.
- **Baseline.** `font_metrics::ascent` is the baseline, which comes from the ink:
  - The digits and the lowercase letters without descenders (`0-9 a b c d e h i k l m n o r s t
    u v w x z`) vote for the row their ink ends on. If at least five have ink and two-thirds of
    those end on one row, that row is the baseline. Other glyphs can outvote the letters: Sherlock
    Holmes's capitals dip a row below the line, and Red Alert 2's ideographs fill the cell.
  - Otherwise every glyph votes, and the baseline is the row where most glyphs' ink ends.
  - Glyphs without ink do not vote, and equal glyphs vote once (Space Quest V fills its unused
    codes with copies of one dot, which would outvote the letters).

  No format stores a baseline to rely on. JazzFntC's header holds the line height (how far Jazz
  Jackrabbit moves down a line, often less than the tallest glyph). The byte the editor read as
  ESI's baseline holds 10 in Empire's GOTHIC1.ESI, inside letters that end on row 16. The byte it
  read as Dynamix v4-v6's is, in v6, the row Front Page Sports Football Pro draws its underline
  on; ScummVM's Dynamix engine does not read it in v4 and v5. Betrayal at Krondor and Rise of the
  Dragon store the row their ink gives, but Football Pro leaves it at 7 in fonts whose letters
  end elsewhere (MEDCHISL.FNT: row 10).
- **Gap.** BitFonts, MythFont and CentFont set one pixel between characters (a MythFont space
  then advances 5, as Sherlock Holmes draws it; Centurion's font descriptors, in the game's code,
  say 1) and D2K reads the gap from its header, all as `glyph_spacing::c_space`. An XLIB glyph
  whose ink passes its width keeps its ink, with a C-space below 0 that brings the advance back
  to its width: FIXED6X8's 127 is 7 pixels of ink, 6 of advance. GrafX's bitmap fonts set the
  distance their header gives; its 8-bit fonts, the SPX Library's and Pix2's move by each
  glyph's own width and a pixel or two, as their libraries drew them (each built-in
  collection's header gives its rule).

## Character sets

Codes keep the bytes the game used. Fonts are `charset::latin1` ("bytes as they are"). The
exceptions:
- **Jazz Jackrabbit:** `charset::cp437`. The table's accented letters sit at their code
  page 437 codes.
- **Space Quest V (DYN SQ5):** `charset::cp437`. Sierra's fonts draw code page 437 above 0x7F
  (the French release's 0x82 is é, 0x9B ¢, 0x9E ₧).
- **XLIB:** `charset::cp437`. FIXED6X8 and VAR6X8 draw page 437's arrows at 30 and 31, and
  FIXED6X8 its house at 127.
- **GrafX, the SPX Library, Pix2:** `charset::cp437`, as DOS drew them.
- **BitFonts with codes above 0xFF:** `charset::unicode`.

## Where onyx_font differs from the editor

- WWFont v4 does not check the file size in its header. Tiberian Sun's six fonts all claim 9,798
  bytes and all carry leftover bytes after their glyphs (in four, the tail of the older font Red
  Alert 2 ships). Every glyph's data must lie inside the file instead. The editor refused five of
  the six.
- The editor's BitFont loader accepted any signature. onyx_font needs "FoNt" or "tNoF".
- The editor's Unicode BitFont loader stopped at the first unused table entry. onyx_font reads
  every entry the table points to.
- The editor read Dynamix v4-v6 glyph offsets as signed 16-bit values. Its writer stores them
  unsigned, and onyx_font reads them unsigned.
- Packed data that ends early, an RLE run of no bytes, and an LZW code past the entry being
  made are refused. The editor filled zeros or read garbage.
- DYN v6's byte 0x14 is read as flags, as Front Page Sports Football Pro reads it: glyphs of 1
  bit, and glyphs all of the font's width without offset and width tables. The editor read only
  8-bit glyphs of their own widths, and wrote its width less its baseline into that byte.
- Dynamix v4-v6's byte the editor read as the baseline is not used (see Baseline).
- In the baseline heuristic, the digits and lowercase letters decide when they agree; glyphs
  without ink do not vote (in the editor they voted for row 0), and equal glyphs vote once (in
  the editor each copy voted).
- MythFont and CentFont set one pixel between characters, as Sherlock Holmes and Centurion draw
  them; the editor set none (for CentFont it padded only its preview).
- ESI's byte 0x0A is not read as the baseline, which the editor took it for (see Baseline).
- WW BitFont (NoX)'s u32 at 0x14 is the number of ranges of codes, and each range names the glyph
  of its first code, as Nox reads them. The editor read the field as bits per pixel and one range
  from the first glyph. For Nox's own fonts, one range from glyph 0, both read the same glyphs.
- Nox's short header (its number.fnt) is read; the editor does not read it.
- TranFont has 96 glyphs, codes 0x20-0x7F, as ScummVM's Comprehend engine reads it. The editor
  read on to the end of the file: 31 more glyphs of padding (Transylvania's: blank but one stray
  dash at 0x80).
- Some files are refused because the editor could not load them either: it threw an exception
  outside its "not this format" errors. Examples:
  - JazzFnt with more glyphs than its table;
  - ESI whose slot shift falls before the first slot;
  - fonts whose codes would run past 255.
- The editor's MK font type has no failure conditions, and the editor does not detect it.
  onyx_font does not port it.
