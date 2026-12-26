if(TARGET ladybyte-pangocairo)
    return()
endif()

add_library(ladybyte-pangocairo INTERFACE)
block()
    set(root "")
    if(WIN32 AND MSVC AND CMAKE_HOST_WIN32 AND NOT CMAKE_CROSSCOMPILING)
        include("${CMAKE_CURRENT_LIST_DIR}/WindowsDependencies.cmake")
        ladybyte_windows_dependency_root(root)
        set(search PATHS "${root}" "${root}/include" NO_DEFAULT_PATH)
        set(search_lib PATHS "${root}/lib" NO_DEFAULT_PATH)
    else()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(PANGO QUIET IMPORTED_TARGET pangocairo>=1.50 harfbuzz)
            if(TARGET PkgConfig::PANGO)
                target_link_libraries(ladybyte-pangocairo INTERFACE PkgConfig::PANGO)
                return()
            endif()
        endif()
        set(search "")
        set(search_lib "")
    endif()

    find_path(lb_pango_include pango/pangocairo.h PATH_SUFFIXES pango-1.0 ${search} NO_CACHE REQUIRED)
    find_path(lb_cairo_include cairo.h PATH_SUFFIXES cairo ${search} NO_CACHE REQUIRED)
    find_path(lb_glib_include glib.h PATH_SUFFIXES glib-2.0 ${search} NO_CACHE REQUIRED)
    find_path(lb_glib_config glibconfig.h PATH_SUFFIXES lib/glib-2.0/include lib64/glib-2.0/include
        lib/${CMAKE_LIBRARY_ARCHITECTURE}/glib-2.0/include ${search} NO_CACHE REQUIRED)
    find_path(lb_hb_include hb.h PATH_SUFFIXES harfbuzz ${search} NO_CACHE REQUIRED)
    find_library(lb_pangocairo NAMES pangocairo-1.0 pangocairo ${search_lib} NO_CACHE REQUIRED)
    find_library(lb_pango NAMES pango-1.0 pango ${search_lib} NO_CACHE REQUIRED)
    find_library(lb_cairo NAMES cairo cairo-2 ${search_lib} NO_CACHE REQUIRED)
    find_library(lb_gobject NAMES gobject-2.0 gobject ${search_lib} NO_CACHE REQUIRED)
    find_library(lb_glib NAMES glib-2.0 glib ${search_lib} NO_CACHE REQUIRED)
    find_library(lb_hb NAMES harfbuzz ${search_lib} NO_CACHE REQUIRED)

    set(includes "${lb_pango_include}" "${lb_cairo_include}" "${lb_glib_include}"
        "${lb_glib_config}" "${lb_hb_include}")
    set(libraries "${lb_pangocairo}" "${lb_pango}" "${lb_cairo}" "${lb_gobject}" "${lb_glib}" "${lb_hb}")
    if(root)
        ladybyte_windows_verify_link(LADYBYTE_PANGO_LINKS
            [=[#include <pango/pangocairo.h>
#include <hb.h>
#if !PANGO_VERSION_CHECK(1, 56, 0)
#error Pango 1.56 or newer is required for application font support
#endif
int main() { auto* map = pango_cairo_font_map_new(); auto* b = hb_buffer_create(); hb_buffer_destroy(b); g_object_unref(map); return 0; }]=]
            "${includes}" "${libraries}")
        set_property(TARGET ladybyte-pangocairo PROPERTY LADYBYTE_RUNTIME_DIR "${root}/bin")
        set_property(TARGET ladybyte-pangocairo PROPERTY LADYBYTE_WINDOWS_DEPS_ROOT "${root}")
    endif()
    target_include_directories(ladybyte-pangocairo SYSTEM INTERFACE ${includes})
    target_link_libraries(ladybyte-pangocairo INTERFACE ${libraries})
endblock()
