# onyx_font

[![CI](https://github.com/devbrain/onyx_font/actions/workflows/ci.yml/badge.svg)](https://github.com/devbrain/onyx_font/actions/workflows/ci.yml)

A modern C++20 library for loading, manipulating, and rendering fonts from multiple formats including Windows FON/FNT, TrueType, OpenType, Borland BGI files, 27 bitmap font formats of DOS and Windows games, and the fonts of XLIB, GrafX, the SPX Library and Pix2, DOS graphics libraries.

---

## Features

- **Multi-format support** - Load fonts from TTF, OTF, TTC, Windows FON/FNT, GEM, and Borland BGI files
- **Game fonts** - 27 bitmap font formats of DOS and Windows games and tools (Westwood, Dynamix, Jazz Jackrabbit, ...), ported from Nyerguds' Westwood Font Editor, and Nox's as OpenNox reads them; tested on fonts from the games themselves
- **Built-in fonts** - IBM's BIOS fonts (8x8, 8x14, 8x16) and 136 fonts of DOS programs and graphics libraries of the 1990s, byte for byte and spaced as their libraries drew them: XLIB's 9, Jou-Nan Chen's 34, Cyest Graph's 61, GrafX's 24 (one of them a vector font), the SPX Library's 7 and Pix2's 1
- **Extensible architecture** - Add custom format decoders without modifying library source
- **Automatic format detection** - Analyze font containers and enumerate embedded fonts
- **High-quality rendering** - Antialiased text rasterization with subpixel positioning
- **GPU-friendly architecture** - Texture atlas with glyph caching for hardware-accelerated rendering
- **Full Unicode support** - UTF-8 text handling with complete codepoint iteration
- **Character sets for 8-bit fonts** - Unicode text finds the right glyph in CP437 (the BIOS fonts, OEM fonts) and Windows-1252 fonts; Windows fonts take theirs from the file
- **Text layout** - Measurement, alignment, and word wrapping
- **Font conversion** - Convert vector and TrueType fonts to bitmap format
- **Self-contained build** - CMake fetches every dependency; the Windows FON and TrueType loaders can be left out to drop libexe and FreeType

## Supported Formats

| Format | Extension | Description |
|--------|-----------|-------------|
| TrueType | .ttf | Scalable outline font |
| OpenType | .otf | Scalable outline font with advanced features |
| TrueType Collection | .ttc | Multiple fonts in a single file |
| Windows NE FON | .fon | 16-bit Windows executable with font resources |
| Windows PE FON | .fon | 32/64-bit Windows executable with font resources |
| Windows FNT | .fnt | Raw Windows font resource |
| GEM | .fnt, .gft | GEM/Atari ST bitmap font |
| Borland BGI | .chr | Borland Graphics Interface stroke font |
| Raw BIOS | .bin | VGA/EGA font dumps (8x8, 8x14, 8x16) |
| Game fonts | .fnt, .fon, .f4, .f16, .esi, .pr, .000, .0fn, .ppp, .vgs, .gda | 27 game formats: Westwood, Dynamix, Jazz Jackrabbit, ... (see [Game Fonts](docs/game_fonts.md)) |
| XLIB | .fnt | XLIB's user fonts, fixed or proportional, up to 8 pixels wide |
| GrafX | .chs | GrafX's fonts: 1-bit and 8-bit bitmap fonts, and vector fonts |
| SPX Library | .sfn | SPX's fonts, a sprite a glyph in up to 256 colours |
| Pix2 | .fnt | Pix2's fonts, up to 8 x 8, mono or in colours |

## Requirements

- A C++20 compiler; CI builds with GCC 11 and 13, Clang 17 and 18, Apple Clang, MSVC and clang-cl
- CMake 3.20 or higher
- Network access when configuring: CMake fetches neutrino-cmake and the dependencies

## Installation

### Using CMake FetchContent (Recommended)

```cmake
include(FetchContent)

FetchContent_Declare(
    onyx_font
    GIT_REPOSITORY https://github.com/devbrain/onyx_font.git
    GIT_TAG        master
)

FetchContent_MakeAvailable(onyx_font)

target_link_libraries(your_target PRIVATE neutrino::onyx_font)
```

### Building from Source

```bash
git clone https://github.com/devbrain/onyx_font.git
cd onyx_font
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

## Quick Start

```cpp
#include <onyx_font/font_factory.hh>
#include <onyx_font/text/font_source.hh>
#include <onyx_font/text/text_rasterizer.hh>
#include <onyx_font/text/raster_target.hh>

#include <cmath>

using namespace onyx_font;

// Load a TrueType font
std::vector<uint8_t> font_data = read_file("arial.ttf");
ttf_font ttf = font_factory::load_ttf(font_data);

// A rasterizer drawing it 24 pixels high
text_rasterizer rasterizer(font_source::from_ttf(ttf));
rasterizer.set_size(24.0f);

// Measure text
text_extents extents = rasterizer.measure_text("Hello, World!");

// Render to a grayscale buffer the text fits, its baseline the ascent down
owned_grayscale_target target(static_cast<int>(std::ceil(extents.width)),
                              static_cast<int>(std::ceil(extents.height)));
rasterizer.rasterize_text("Hello, World!", target, 0, static_cast<int>(std::ceil(extents.ascent)));
```

### Analyzing Font Files

```cpp
#include <onyx_font/font_factory.hh>

auto data = read_file("system.fon");
container_info info = font_factory::analyze(data);

std::cout << "Format: " << font_factory::format_name(info.format) << "\n";
std::cout << "Contains " << info.fonts.size() << " fonts\n";

for (const auto& entry : info.fonts) {
    std::cout << "  " << entry.name
              << " (" << font_factory::type_name(entry.type) << ")"
              << " " << entry.pixel_height << "px\n";
}
```

### Using the Font Registry

The `font_registry` provides direct access to format decoders:

```cpp
#include <onyx_font/font_registry.hh>

auto& registry = onyx_font::font_registry::instance();

// Find decoder by sniffing file data
if (auto* decoder = registry.find_bitmap_decoder(file_data)) {
    auto entries = decoder->enumerate(file_data);
    auto font = decoder->load(file_data, 0);
}

// Find decoder by name
if (auto* decoder = registry.find_vector_decoder("bgi")) {
    auto font = decoder->load(bgi_data);
}

// List all registered decoders
for (std::size_t i = 0; i < registry.bitmap_decoder_count(); ++i) {
    std::cout << registry.bitmap_decoder_at(i)->name() << "\n";
}
```

### Loading Game Fonts

Game fonts load through the registry too, detected from the data or by decoder name:

```cpp
#include <onyx_font/font_registry.hh>

auto& registry = onyx_font::font_registry::instance();

// Detected from the data (Dune II's 6P.FNT, Nox's default.fnt, ...)
if (const auto* decoder = registry.find_bitmap_decoder(file_data)) {
    onyx_font::bitmap_font font = decoder->load(file_data, 0);
}

// By name: formats detection skips, such as WWFont v1's bare 1,024 bytes
onyx_font::bitmap_font font = registry.find_bitmap_decoder("ww_v1")->load(file_data, 0);
```

See [Game Fonts](docs/game_fonts.md) for the formats, how their glyphs, metrics and character sets
load, and where onyx_font differs from Westwood Font Editor.

### Adding Custom Format Support

Extend the library with custom font format decoders without modifying library source:

```cpp
#include <onyx_font/decoder.hh>
#include <onyx_font/font_registry.hh>

// Implement a custom bitmap font decoder (e.g., Linux PSF format)
class psf_decoder : public onyx_font::bitmap_font_decoder {
public:
    std::string_view name() const noexcept override {
        return "psf";
    }

    std::span<const std::string_view> extensions() const noexcept override {
        static constexpr std::string_view ext[] = {".psf", ".psfu"};
        return ext;
    }

    bool sniff(std::span<const std::uint8_t> data) const noexcept override {
        if (data.size() < 4) return false;
        // PSF2 magic: 0x72 0xb5 0x4a 0x86
        return data[0] == 0x72 && data[1] == 0xb5 &&
               data[2] == 0x4a && data[3] == 0x86;
    }

    std::vector<onyx_font::font_entry> enumerate(
        std::span<const std::uint8_t> data) const override {
        // Parse PSF header and return font metadata
        // ...
    }

    onyx_font::bitmap_font load(
        std::span<const std::uint8_t> data,
        std::size_t index) const override {
        // Parse and return the bitmap font
        // ...
    }
};

// Register at program startup
void init_custom_fonts() {
    onyx_font::font_registry::instance()
        .register_decoder(std::make_unique<psf_decoder>());
}
```

Three decoder base classes are available:
- `bitmap_font_decoder` - For raster formats (PSF, BDF, PCF, etc.)
- `vector_font_decoder` - For stroke-based formats (Hershey, etc.)
- `outline_font_decoder` - For outline formats (WOFF, Type1, etc.)

A bitmap decoder whose `sniff()` random data could pass overrides `auto_detect()` to return
false: detection then skips it, and it loads by name.

### GPU Text Rendering with Glyph Cache

```cpp
#include <onyx_font/text/glyph_cache.hh>
#include <onyx_font/text/text_renderer.hh>

// A glyph cache drawing the font 24 pixels high into texture atlases. my_gpu_atlas satisfies
// the atlas_surface concept (memory_atlas is the library's own, in memory).
glyph_cache<my_gpu_atlas> cache(font_source::from_ttf(ttf), 24.0f,
                                {.atlas_size = 512, .pre_cache_ascii = true});
text_renderer<my_gpu_atlas> renderer(cache);

// Each glyph: its rectangle in an atlas, drawn at (x, y)
auto blit = [](const my_gpu_atlas& atlas, glyph_rect src, float x, float y) {
    draw_textured_quad(atlas.texture(), src.x, src.y, src.w, src.h, x, y);
};

renderer.draw("Hello, GPU!", 100.0f, 100.0f, blit); // y is the top of the text
```

## CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `NEUTRINO_ONYX_FONT_BUILD_TESTS` | ON* | Build unit tests |
| `NEUTRINO_ONYX_FONT_BUILD_EXAMPLES` | ON* | Build example applications |
| `NEUTRINO_ONYX_FONT_BUILD_DEMOS` | ON* | Build the SDL demos with the examples (ImGui demo, text scroller; SDL2 or SDL3) |
| `NEUTRINO_ONYX_FONT_BUILD_DOCS` | OFF | Build Doxygen documentation |
| `NEUTRINO_ONYX_FONT_BUILD_SHARED` | `BUILD_SHARED_LIBS`, else OFF | Build a shared library (OFF: static) |
| `NEUTRINO_ONYX_FONT_LOADER_FON` | ON | Windows/OS2 .FON, .FNT and LX font loader (pulls libexe) |
| `NEUTRINO_ONYX_FONT_LOADER_TTF` | ON | TrueType/OpenType loader and FreeType-backed converter (pulls FreeType) |

*ON when onyx_font is the top-level project, OFF when included via FetchContent.

## Documentation

- **[Programmer's Guide](docs/programmers_guide.md)** - Comprehensive usage guide with examples
- **[Game Fonts](docs/game_fonts.md)** - The game font formats, how they load, and where they differ from Westwood Font Editor
- **API Reference** - Generated with Doxygen (build with `-DNEUTRINO_ONYX_FONT_BUILD_DOCS=ON`)

### Building Documentation

```bash
cmake .. -DNEUTRINO_ONYX_FONT_BUILD_DOCS=ON
cmake --build . --target docs
```

## Project Structure

```
onyx_font/
├── include/onyx_font/       # Public headers
│   ├── bitmap_font.hh       # Raster font class
│   ├── vector_font.hh       # Stroke-based font class
│   ├── ttf_font.hh          # TrueType/OpenType font class
│   ├── font_factory.hh      # Font loading and format detection
│   ├── font_registry.hh     # Decoder registry (extension API)
│   ├── decoder.hh           # Decoder base classes
│   ├── font_converter.hh    # Font conversion utilities
│   ├── charset.hh           # Character sets of 8-bit fonts
│   ├── text/                # Text rendering subsystem
│   │   ├── font_source.hh   # Unified font abstraction
│   │   ├── text_rasterizer.hh
│   │   ├── text_renderer.hh
│   │   ├── glyph_cache.hh   # Atlas-based caching
│   │   └── ...
│   └── utils/               # Utility classes
├── src/onyx_font/           # Implementation
│   └── loader/game/         # The game font formats
├── examples/                # Example application and SDL demos
├── test/                    # Unit tests
│   └── testdata/game/       # Fonts from the games themselves
└── docs/                    # Documentation
```

## Examples

The `examples/` directory contains:

- **text_rendering_demo** - Loads a TTF, bitmap or vector font and renders text through a glyph cache to a PGM image (`text_rendering_demo <font_file> [text]`)
- **imgui_demo** - Interactive font demo with SDL, OpenGL 3 and ImGui
- **text_scroller** - Demoscene-style horizontal text scroller with SDL

The two demos need SDL2 or SDL3. Build the examples with:

```bash
cmake .. -DNEUTRINO_ONYX_FONT_BUILD_EXAMPLES=ON -DNEUTRINO_ONYX_FONT_BUILD_DEMOS=ON
cmake --build .
```

## Testing

```bash
cmake .. -DNEUTRINO_ONYX_FONT_BUILD_TESTS=ON
cmake --build .
ctest --output-on-failure
```

Besides fonts written for the tests, the game font tests read fonts from the games themselves
(`test/testdata/game`). Each of those was checked glyph by glyph against a decoder written
separately: ScummVM's, OpenJazz's or OpenNox's reading of the format, or the game's own drawing
code (`test/test_game_fonts_real.cc` names which, game by game).

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

The built-in BIOS fonts (`bios_font_8x8()`, `bios_font_8x14()`, `bios_font_8x16()`, and their
ROM tables, `bios_font_8x8_rows()` and the others) have IBM's glyphs, as VileR's [Ultimate Oldschool PC Font Pack](https://int10h.org/oldschool-pc-fonts/)
gives them in Bm437_IBM_BIOS, Bm437_IBM_EGA_8x14 and Bm437_IBM_VGA_8x16. The pack's readme says
that "the raw bitmap typefaces are not copyrightable" (in the US) and that VileR does "not claim
any rights to the original raster binary data charsets"; its own font files are CC BY-SA 4.0.

The built-in XLIB fonts (`xlib_font()` and `xlib_font_file()`) are the nine fonts of
XLIB (its tenth .FNT file, 6X8B, is a copy of FIXED6X8), Themie Gouthas' Mode X library for DOS
(with code by Matthew MacKenzie), in Tristan Tarrant's conversion for Borland and Turbo Pascal,
unmodified. XLIB.DOC places the library "in the public domain" and asks that it stay there and that
no "modified or incomplete versions of this library" be distributed; its title box reads "I
informally reserve all rights to the code in XLIB", and contributors' rights to their code are
reserved likewise.

The other built-in fonts are their files, unmodified, with their authors' credits. The files are
still their authors'; a bitmap typeface's design is not protected in the US, and in the UK and
Germany its protection, 25 years, has passed.

- `chen_font()`: the 34 fonts of Jou-Nan Chen's VGA and SuperVGA programs for DOS, "Copyright (C)
  1994 by Jou-Nan Chen" (National Chung-Hsing University, Taiwan). His notes ask that the
  copyright of his data be written where it is used, and that it not be used commercially.
- `cygraph_font()`: 61 of the fonts of Cyest Graph 3.2, the graphics unit of Cyest Desk 3.0,
  "Copyright (c) 1997 Prana's PC. All right reserved." The other three are copies of IBM's
  BIOS fonts.
- `grafx_font()` and `grafx_vector_font()`: the 24 fonts of GrafX 1.4, "(c) 1996-1998 by Stefan
  Goehler, Germany", which GRAFX.TXT calls freeware but for commercial use. Its other three
  fonts are copies of IBM's BIOS fonts.
- `spx_font()`: the seven fonts of the SPX Library 3.0's font demo, "The SPX Library Copyright
  1993 Scott D. Ramsay", a shareware library whose notes ask that it be passed on with all its
  files.
- `pix2_font()`: SMALL.FNT of Pix2 1.4.1, "Copyright(c)1997, Jonathan Nicolas, Ethan Brodsky,
  Jason Morriss, Yuri Kirsanov".

## Contributing

Contributions are welcome. Please ensure that:

1. Code follows the existing style (C++20, no exceptions in hot paths)
2. New features include appropriate tests
3. Public APIs are documented with Doxygen comments
4. Commits are atomic and have descriptive messages

## Acknowledgments

This library uses the following open-source components:

- [FreeType](https://freetype.org/) - TrueType/OpenType font parsing and rasterization
- [mzexplode](https://github.com/devbrain/mz-explode) - NE/PE/LX executable parsing
- [datascript](https://github.com/devbrain/datascript) - Binary data structure parsing
- [euler](https://github.com/devbrain/euler) - Line rasterization algorithms
- [failsafe](https://github.com/devbrain/failsafe) - Error handling utilities

The game font loaders are ported from Nyerguds' [Westwood Font Editor](http://nyerguds.arsaneus-design.com/project_stuff/2016/WWFontEditor/) (WTFPL); Nox's fonts are read after [opennox-lib](https://github.com/noxworld-dev/opennox-lib)'s decoder (MIT).

---


