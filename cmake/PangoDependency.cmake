if(TARGET ladybyte-pangocairo)
    return()
endif()

add_library(ladybyte-pangocairo INTERFACE)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(PANGO QUIET IMPORTED_TARGET pangocairo>=1.50 harfbuzz)
    if(TARGET PkgConfig::PANGO)
        target_link_libraries(ladybyte-pangocairo INTERFACE PkgConfig::PANGO)
        return()
    endif()
endif()

block()
    # Gvsbuild packages the Meson-built stack as an MSVC SDK. Keep its search
    # prefix local so unrelated dependencies cannot pick up libraries from it.
    if(WIN32 AND MSVC AND MSVC_CXX_ARCHITECTURE_ID STREQUAL "x64")
        find_path(PANGO_INCLUDE_DIR pango/pangocairo.h PATH_SUFFIXES pango-1.0 NO_CACHE)
        if(NOT PANGO_INCLUDE_DIR)
            include(FetchContent)
            FetchContent_Declare(ladybyte_gvsbuild
                URL https://github.com/wingtk/gvsbuild/releases/download/2026.12.0/GTK4_Gvsbuild_2026.12.0_x64.zip
                URL_HASH SHA256=f79c14dd320d1afd62baf2652d62ee96a589a418b43ed4f3772c70fc9df92610)
            FetchContent_MakeAvailable(ladybyte_gvsbuild)
            list(PREPEND CMAKE_PREFIX_PATH "${ladybyte_gvsbuild_SOURCE_DIR}")
            message(STATUS "Ladybyte Pango runtime directory: ${ladybyte_gvsbuild_SOURCE_DIR}/bin")
        endif()
    endif()

    find_path(PANGO_INCLUDE_DIR pango/pangocairo.h PATH_SUFFIXES pango-1.0 NO_CACHE REQUIRED)
    find_path(CAIRO_INCLUDE_DIR cairo.h PATH_SUFFIXES cairo NO_CACHE REQUIRED)
    find_path(GLIB_INCLUDE_DIR glib.h PATH_SUFFIXES glib-2.0 NO_CACHE REQUIRED)
    find_path(GLIB_CONFIG_INCLUDE_DIR glibconfig.h
        PATH_SUFFIXES lib/glib-2.0/include lib64/glib-2.0/include
                      lib/${CMAKE_LIBRARY_ARCHITECTURE}/glib-2.0/include NO_CACHE REQUIRED)
    find_path(HARFBUZZ_INCLUDE_DIR hb.h PATH_SUFFIXES harfbuzz NO_CACHE REQUIRED)
    find_library(PANGOCAIRO_LIBRARY NAMES pangocairo-1.0 pangocairo NO_CACHE REQUIRED)
    find_library(PANGO_LIBRARY NAMES pango-1.0 pango NO_CACHE REQUIRED)
    find_library(CAIRO_LIBRARY NAMES cairo cairo-2 NO_CACHE REQUIRED)
    find_library(GOBJECT_LIBRARY NAMES gobject-2.0 gobject NO_CACHE REQUIRED)
    find_library(GLIB_LIBRARY NAMES glib-2.0 glib NO_CACHE REQUIRED)
    find_library(HARFBUZZ_LIBRARY NAMES harfbuzz NO_CACHE REQUIRED)
    if(WIN32)
        get_filename_component(sdk_bin "${PANGO_INCLUDE_DIR}/../../bin" ABSOLUTE)
        if(IS_DIRECTORY "${sdk_bin}")
            set_property(TARGET ladybyte-pangocairo PROPERTY LADYBYTE_RUNTIME_DIR "${sdk_bin}")
        endif()
    endif()
    target_include_directories(ladybyte-pangocairo SYSTEM INTERFACE
        "${PANGO_INCLUDE_DIR}" "${CAIRO_INCLUDE_DIR}" "${GLIB_INCLUDE_DIR}"
        "${GLIB_CONFIG_INCLUDE_DIR}" "${HARFBUZZ_INCLUDE_DIR}")
    target_link_libraries(ladybyte-pangocairo INTERFACE
        "${PANGOCAIRO_LIBRARY}" "${PANGO_LIBRARY}" "${CAIRO_LIBRARY}"
        "${GOBJECT_LIBRARY}" "${GLIB_LIBRARY}" "${HARFBUZZ_LIBRARY}")
endblock()
