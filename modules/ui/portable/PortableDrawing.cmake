# The display-list recorder is header-only. Portable renderers share its
# value types without linking desktop Cairo or Pango into their application.
function(ladybyte_portable_drawing target)
    get_filename_component(modules "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../.." ABSOLUTE)
    set(headers "${CMAKE_CURRENT_BINARY_DIR}/drawing-headers")
    file(MAKE_DIRECTORY "${headers}/ladybyte/text")
    # TextLayout and GlyphRun are retained value types. Native text shaping
    # remains a desktop service; no portable implementation is implied.
    file(CONFIGURE OUTPUT "${headers}/ladybyte/text/export.h" CONTENT "#pragma once\n#define LB_TEXT_API\n" @ONLY)
    target_include_directories(${target} PUBLIC "${modules}/graphics/include"
        "${modules}/text/include" "${headers}")
endfunction()
