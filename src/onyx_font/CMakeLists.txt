# =============================================================================
# onyx_font Library
# =============================================================================

include(GenerateExportHeader)
include(FetchContent)

# =============================================================================
# Dependencies
# =============================================================================

# mz-explode - Windows executable format library (only needed for FON loader)
if(NEUTRINO_ONYX_FONT_LOADER_FON)
    include(${NEUTRINO_CMAKE_DIR}/deps/mz-explode.cmake)
    neutrino_fetch_mzexplode()
endif()

# failsafe - Error handling library
include(${NEUTRINO_CMAKE_DIR}/deps/failsafe.cmake)
neutrino_fetch_failsafe()

# DataScript - Binary format parser generator
include(${NEUTRINO_CMAKE_DIR}/deps/datascript.cmake)
neutrino_fetch_datascript()

# euler - Line rasterization library (for vector fonts)
include(${NEUTRINO_CMAKE_DIR}/deps/euler.cmake)
neutrino_fetch_euler()

# FreeType - High-quality font rendering with proper hinting and styling
# (only needed for TTF / OTF / TTC support and the freetype-based converter)
if(NEUTRINO_ONYX_FONT_LOADER_TTF AND NOT TARGET freetype)
    include(FetchContent)

    # Disable all optional dependencies for minimal portable build
    set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)

    FetchContent_Declare(freetype
        GIT_REPOSITORY https://github.com/freetype/freetype.git
        GIT_TAG VER-2-13-3
        GIT_SHALLOW TRUE
        PATCH_COMMAND ${CMAKE_COMMAND} -P ${NEUTRINO_CMAKE_DIR}/patches/patch_cmake_minimum.cmake
    )
    FetchContent_MakeAvailable(freetype)
endif()


# =============================================================================
# DataScript Code Generation
# =============================================================================

datascript_generate(
    TARGET onyx_font_parsers
    SCHEMAS
        ${CMAKE_CURRENT_SOURCE_DIR}/formats/bgi.ds
        ${CMAKE_CURRENT_SOURCE_DIR}/formats/gem.ds
    OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated
    IMPORT_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    INCLUDE_DIRS ${CMAKE_CURRENT_BINARY_DIR}
    PRESERVE_PACKAGE_DIRS ON
)

# =============================================================================
# Library Target
# =============================================================================

if(NEUTRINO_ONYX_FONT_BUILD_SHARED)
    add_library(onyx_font SHARED)
else()
    add_library(onyx_font STATIC)
endif()

# Create neutrino:: alias
add_library(neutrino::onyx_font ALIAS onyx_font)
# Legacy alias for compatibility
add_library(onyx::font ALIAS onyx_font)

target_sources(onyx_font PRIVATE
    charset.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/charset.hh

    bitmap_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/bitmap_font.hh

    vector_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/vector_font.hh

    font_factory.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/font_factory.hh

    bios_font_8x8.cc
    bios_font_8x14.cc
    bios_font_8x16.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/bios_font.hh

    embedded_files.hh
    xlib_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/xlib_font.hh
    chen_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/chen_font.hh
    cygraph_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/cygraph_font.hh
    grafx_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/grafx_font.hh
    spx_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/spx_font.hh
    pix2_font.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/pix2_font.hh

    font_registry.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/font_registry.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/decoder.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/font_entry.hh

    loader/loaders.hh

    loader/bgi_fon.cc
    loader/gem_fon.cc

    # Game fonts, ported from Nyerguds' Westwood Font Editor
    loader/game/game_font.cc
    loader/game/game_font.hh
    loader/game/formats.cc
    loader/game/formats.hh
    loader/game/decompress.cc
    loader/game/decompress.hh
    loader/game/westwood.cc
    loader/game/dynamix.cc
    loader/game/jazz.cc
    loader/game/misc.cc
    loader/game/xlib.cc
    loader/game/grafx.cc
    loader/game/spx.cc

    utils/bitmap_glyphs_storage.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/utils/bitmap_glyphs_storage.hh

    # Text rendering module
    text/utf8.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/utf8.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/types.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/raster_target.hh

    text/font_source.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/font_source.hh

    text/text_rasterizer.cc
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/text_rasterizer.hh

    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/atlas_surface.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/glyph_cache.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/glyph_rasterizer.hh
    ${PROJECT_SOURCE_DIR}/include/onyx_font/text/text_renderer.hh
)

# FON (Windows .FON / .FNT, OS/2 LX font resources) loader — pulls libexe.
# Compile def is PUBLIC because loaders.hh (gated by ONYX_FONT_HAS_LOADER_FON)
# is included by the library's internal .cc files only, but consumers may
# want to #if on the same macro to know whether the loader code is present.
if(NEUTRINO_ONYX_FONT_LOADER_FON)
    target_sources(onyx_font PRIVATE
        loader/win_fon.cc
        loader/win_vector_fon.cc
    )
    target_compile_definitions(onyx_font PUBLIC ONYX_FONT_HAS_LOADER_FON=1)
endif()

# TTF / OTF / TTC loader and FreeType-backed converter — pulls FreeType.
# Compile def is PUBLIC because font_source.hh's `from_ttf` / `from_ttf_bytes`
# declarations are gated by ONYX_FONT_HAS_LOADER_TTF; consumers including
# the header must see the same macro to compile against those overloads.
if(NEUTRINO_ONYX_FONT_LOADER_TTF)
    target_sources(onyx_font PRIVATE
        ttf_font.cc
        ${PROJECT_SOURCE_DIR}/include/onyx_font/ttf_font.hh

        utils/freetype_font.cc
        ${PROJECT_SOURCE_DIR}/include/onyx_font/utils/freetype_font.hh

        font_converter.cc
        ${PROJECT_SOURCE_DIR}/include/onyx_font/font_converter.hh
    )
    target_compile_definitions(onyx_font PUBLIC ONYX_FONT_HAS_LOADER_TTF=1)
endif()

# =============================================================================
# Built-in fonts: their files, embedded in each enum's order
# =============================================================================

include(${PROJECT_SOURCE_DIR}/cmake/onyx_font_embed.cmake)
set(_fonts ${PROJECT_SOURCE_DIR}/data/fonts)

onyx_font_embed(onyx_font xlib FILES
    "${_fonts}/xlib/TINY4.FNT"
    "${_fonts}/xlib/SMALTHIN.FNT"
    "${_fonts}/xlib/FIXED6X8.FNT"
    "${_fonts}/xlib/VAR6X8.FNT"
    "${_fonts}/xlib/CRISP6X9.FNT"
    "${_fonts}/xlib/VARSWISL.FNT"
    "${_fonts}/xlib/VARSWISB.FNT"
    "${_fonts}/xlib/MODERNB.FNT"
    "${_fonts}/xlib/TIMPANI.FNT"
)

onyx_font_embed(onyx_font chen FILES
    "${_fonts}/chen/0606.FNT"
    "${_fonts}/chen/0608.FNT"
    "${_fonts}/chen/0808ART.FNT"
    "${_fonts}/chen/0808COM.FNT"
    "${_fonts}/chen/0808OLD.FNT"
    "${_fonts}/chen/0808ONE#.FNT"
    "${_fonts}/chen/0808SIM#.FNT"
    "${_fonts}/chen/0808SPC.FNT"
    "${_fonts}/chen/0808SPC2.FNT"
    "${_fonts}/chen/0812ONE.FNT"
    "${_fonts}/chen/0814ONE.FNT"
    "${_fonts}/chen/0912SYS.FNT"
    "${_fonts}/chen/0916COM.FNT"
    "${_fonts}/chen/0916COUR.FNT"
    "${_fonts}/chen/0916OLD.FNT"
    "${_fonts}/chen/0916ROM.FNT"
    "${_fonts}/chen/0916SYS.FNT"
    "${_fonts}/chen/1212SIM#.FNT"
    "${_fonts}/chen/1216ROM#.FNT"
    "${_fonts}/chen/1616BLD#.FNT"
    "${_fonts}/chen/1616CHN.FNT"
    "${_fonts}/chen/1616COM.FNT"
    "${_fonts}/chen/1616CUT.FNT"
    "${_fonts}/chen/1616GTH#.FNT"
    "${_fonts}/chen/1616HND.FNT"
    "${_fonts}/chen/1616LCD.FNT"
    "${_fonts}/chen/1616OLD.FNT"
    "${_fonts}/chen/1616ROM#.FNT"
    "${_fonts}/chen/1616SIM#.FNT"
    "${_fonts}/chen/1616SPC.FNT"
    "${_fonts}/chen/1616SPC2.FNT"
    "${_fonts}/chen/2424BLD.FNT"
    "${_fonts}/chen/2424ROM.FNT"
    "${_fonts}/chen/2424ROUD.FNT"
)

onyx_font_embed(onyx_font cygraph FILES
    "${_fonts}/cygraph/Alps10Font.bin"
    "${_fonts}/cygraph/Georgianfont.bin"
    "${_fonts}/cygraph/Alps7Font.bin"
    "${_fonts}/cygraph/Alps8Font.bin"
    "${_fonts}/cygraph/Alps9Font.bin"
    "${_fonts}/cygraph/Antiquefont.bin"
    "${_fonts}/cygraph/Font36.bin"
    "${_fonts}/cygraph/Courierfont.bin"
    "${_fonts}/cygraph/Blcksnsffont.bin"
    "${_fonts}/cygraph/Blockfont.bin"
    "${_fonts}/cygraph/Lcdfont.bin"
    "${_fonts}/cygraph/Boldfont.bin"
    "${_fonts}/cygraph/Alps11Font.bin"
    "${_fonts}/cygraph/Bigseriffont.bin"
    "${_fonts}/cygraph/Modernfont.bin"
    "${_fonts}/cygraph/Ocrfont.bin"
    "${_fonts}/cygraph/Cntdownfont.bin"
    "${_fonts}/cygraph/Computerfont.bin"
    "${_fonts}/cygraph/Futurefont.bin"
    "${_fonts}/cygraph/Gaelicfont.bin"
    "${_fonts}/cygraph/Font44.bin"
    "${_fonts}/cygraph/Font8X10.bin"
    "${_fonts}/cygraph/Alpsfont.bin"
    "${_fonts}/cygraph/Cyrillicfont.bin"
    "${_fonts}/cygraph/Alps6Font.bin"
    "${_fonts}/cygraph/Scribblefont.bin"
    "${_fonts}/cygraph/Scriptfont.bin"
    "${_fonts}/cygraph/Script2Font.bin"
    "${_fonts}/cygraph/Dragonfont.bin"
    "${_fonts}/cygraph/Font30.bin"
    "${_fonts}/cygraph/Sidefont.bin"
    "${_fonts}/cygraph/Font3Q.bin"
    "${_fonts}/cygraph/Similitefont.bin"
    "${_fonts}/cygraph/Italicfont.bin"
    "${_fonts}/cygraph/Font8X11Sns.bin"
    "${_fonts}/cygraph/Sanseriffont.bin"
    "${_fonts}/cygraph/Medievalfont.bin"
    "${_fonts}/cygraph/Font8X8Thin.bin"
    "${_fonts}/cygraph/Hollowfont.bin"
    "${_fonts}/cygraph/Frankfrtfont.bin"
    "${_fonts}/cygraph/Fresnofont.bin"
    "${_fonts}/cygraph/Oldengfont.bin"
    "${_fonts}/cygraph/Broadwayfont.bin"
    "${_fonts}/cygraph/Hebrewfont.bin"
    "${_fonts}/cygraph/Italicsfont.bin"
    "${_fonts}/cygraph/Ittfont.bin"
    "${_fonts}/cygraph/Superfont.bin"
    "${_fonts}/cygraph/Greekfont.bin"
    "${_fonts}/cygraph/Romanfont.bin"
    "${_fonts}/cygraph/Thaifont.bin"
    "${_fonts}/cygraph/Thinfont.bin"
    "${_fonts}/cygraph/Hugefont.bin"
    "${_fonts}/cygraph/Hylasfont.bin"
    "${_fonts}/cygraph/Ocr2Font.bin"
    "${_fonts}/cygraph/Smallfont.bin"
    "${_fonts}/cygraph/Font8X14Thi.bin"
    "${_fonts}/cygraph/Smalcapsfont.bin"
    "${_fonts}/cygraph/Stretchfont.bin"
    "${_fonts}/cygraph/Senaplfont.bin"
    "${_fonts}/cygraph/Decofont.bin"
    "${_fonts}/cygraph/Hearstfont.bin"
)

onyx_font_embed(onyx_font grafx FILES
    "${_fonts}/grafx/ANTIQUE.CHS"
    "${_fonts}/grafx/ATRAX.CHS"
    "${_fonts}/grafx/BOLD.CHS"
    "${_fonts}/grafx/BROADWAY.CHS"
    "${_fonts}/grafx/COMPUTER.CHS"
    "${_fonts}/grafx/COURIER.CHS"
    "${_fonts}/grafx/DESCENT.CHS"
    "${_fonts}/grafx/DRAGON.CHS"
    "${_fonts}/grafx/FRANKFRT.CHS"
    "${_fonts}/grafx/FUTURE.CHS"
    "${_fonts}/grafx/HOLLOW.CHS"
    "${_fonts}/grafx/HYENA.CHS"
    "${_fonts}/grafx/ITALIC.CHS"
    "${_fonts}/grafx/LCD.CHS"
    "${_fonts}/grafx/LITE.CHS"
    "${_fonts}/grafx/LITTN2.CHS"
    "${_fonts}/grafx/MEDIEVAL.CHS"
    "${_fonts}/grafx/NEW.CHS"
    "${_fonts}/grafx/OCR.CHS"
    "${_fonts}/grafx/ROMAN.CHS"
    "${_fonts}/grafx/SANS.CHS"
    "${_fonts}/grafx/SCRIBBLE.CHS"
    "${_fonts}/grafx/SCRIPT.CHS"
    "${_fonts}/grafx/STAKKA.CHS"
)

onyx_font_embed(onyx_font spx FILES
    "${_fonts}/spx/STOP.SFN"
    "${_fonts}/spx/DEFSFN.SFN"
    "${_fonts}/spx/MONO8.SFN"
    "${_fonts}/spx/SCIFI.SFN"
    "${_fonts}/spx/WEST.SFN"
    "${_fonts}/spx/SYSF.SFN"
    "${_fonts}/spx/TINY.SFN"
)

onyx_font_embed(onyx_font pix2 FILES
    "${_fonts}/pix2/SMALL.FNT"
)

# =============================================================================
# Target Configuration
# =============================================================================

target_compile_features(onyx_font PUBLIC cxx_std_20)

target_include_directories(onyx_font
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(onyx_font
    PUBLIC
        euler::euler
    PRIVATE
        failsafe
        onyx_font_parsers
)

if(NEUTRINO_ONYX_FONT_LOADER_FON)
    target_link_libraries(onyx_font PRIVATE neutrino::libexe)
endif()

if(NEUTRINO_ONYX_FONT_LOADER_TTF)
    target_link_libraries(onyx_font PRIVATE freetype)
endif()

# Generate portable export header
generate_export_header(onyx_font
    BASE_NAME onyx_font
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/include/onyx_font/export.h
)

# =============================================================================
# Library Properties
# =============================================================================

set_target_properties(onyx_font PROPERTIES
    OUTPUT_NAME onyx_font
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    POSITION_INDEPENDENT_CODE ON
    FOLDER "Libraries"
)

# =============================================================================
# Compiler Warnings
# =============================================================================

neutrino_target_warnings(onyx_font)

# =============================================================================
# Installation
# =============================================================================

if(NEUTRINO_ONYX_FONT_INSTALL)
    include(NeutrinoInstall)

    # Install generated export header
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/onyx_font/export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/onyx_font
    )

    neutrino_install_library(onyx_font
        NAMESPACE neutrino::
        COMPATIBILITY SameMajorVersion
    )
endif()
