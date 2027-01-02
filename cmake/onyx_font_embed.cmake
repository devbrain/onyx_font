# =============================================================================
# onyx_font_embed.cmake — the built-in fonts' files, embedded as C++ arrays
# =============================================================================
#
#   onyx_font_embed(<target> <collection> FILES <file>...)
#
# Writes <binary dir>/embedded/<collection>_files.cc at configure time, defining in
# onyx_font::internal::embedded
#
#   std::span<const std::uint8_t> <collection>_file(std::size_t index);   // empty past the last
#   std::size_t <collection>_file_count() noexcept;
#
# with the files in the order given, byte for byte, and adds it to <target>. The files are
# configure dependencies: changing one configures again. The .cc is rewritten only when its
# contents change, so an unchanged font rebuilds nothing.
# =============================================================================

include_guard(GLOBAL)

function(onyx_font_embed TARGET COLLECTION)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "FILES")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_FILES)
        message(FATAL_ERROR "onyx_font_embed(${TARGET} ${COLLECTION}): give FILES and nothing else")
    endif()
    if(NOT COLLECTION MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "onyx_font_embed(${TARGET}): '${COLLECTION}' is not a lower-case identifier")
    endif()

    set(_arrays "")
    set(_spans "")
    set(_index 0)
    foreach(_file IN LISTS arg_FILES)
        get_filename_component(_path "${_file}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        if(NOT EXISTS "${_path}" OR IS_DIRECTORY "${_path}")
            message(FATAL_ERROR "onyx_font_embed(${TARGET} ${COLLECTION}): no file ${_path}")
        endif()
        file(SIZE "${_path}" _size)
        if(_size EQUAL 0)
            message(FATAL_ERROR "onyx_font_embed(${TARGET} ${COLLECTION}): ${_path} is empty")
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_path}")

        file(READ "${_path}" _hex HEX)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _hex "${_hex}")
        # 16 bytes a line
        string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],){16})" "\\1\n            " _hex "${_hex}")
        get_filename_component(_name "${_path}" NAME)
        string(APPEND _arrays
            "        // ${_name}, ${_size} bytes\n"
            "        constexpr std::uint8_t file_${_index}[] = {\n"
            "            ${_hex}\n"
            "        };\n")
        string(APPEND _spans "            file_${_index},\n")
        math(EXPR _index "${_index} + 1")
    endforeach()

    set(_out "${CMAKE_CURRENT_BINARY_DIR}/embedded/${COLLECTION}_files.cc")
    string(CONCAT _content
        "// Made by onyx_font_embed() from the ${COLLECTION} fonts' files: do not edit.\n"
        "\n"
        "#include <array>\n"
        "#include <cstddef>\n"
        "#include <cstdint>\n"
        "#include <span>\n"
        "\n"
        "namespace onyx_font::internal::embedded {\n"
        "    namespace {\n"
        "        // clang-format off\n"
        "${_arrays}"
        "        // clang-format on\n"
        "\n"
        "        constexpr std::array<std::span<const std::uint8_t>, ${_index}> files{{\n"
        "${_spans}"
        "        }};\n"
        "    }\n"
        "\n"
        "    std::span<const std::uint8_t> ${COLLECTION}_file(std::size_t index) {\n"
        "        return index < files.size() ? files[index] : std::span<const std::uint8_t>{};\n"
        "    }\n"
        "\n"
        "    std::size_t ${COLLECTION}_file_count() noexcept {\n"
        "        return files.size();\n"
        "    }\n"
        "}\n")
    set(_old "")
    if(EXISTS "${_out}")
        file(READ "${_out}" _old)
    endif()
    if(NOT _old STREQUAL _content)
        file(WRITE "${_out}" "${_content}")
    endif()
    target_sources(${TARGET} PRIVATE "${_out}")
endfunction()
