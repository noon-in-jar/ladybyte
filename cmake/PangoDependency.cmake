if(TARGET ladybyte-pangocairo)
    return()
endif()

add_library(ladybyte-pangocairo INTERFACE)
block()
    set(sdk "")
    set(source "")
    set(search "")
    set(search_lib "")
    set(pango_search "")
    set(pango_lib "")
    if(WIN32)
        set(LADYBYTE_PANGO_ROOT "" CACHE PATH "Installed Pango SDK prefix")
        set(LADYBYTE_PANGO_SOURCE_DIR "" CACHE PATH "Local Pango Meson source tree")
        set(sdk "${LADYBYTE_PANGO_ROOT}")
        if(NOT sdk)
            set(sdk "${FETCHCONTENT_SOURCE_DIR_LADYBYTE_GVSBUILD}")
        endif()
        set(source "${LADYBYTE_PANGO_SOURCE_DIR}")
        if(NOT source)
            set(source "${FETCHCONTENT_SOURCE_DIR_LADYBYTE_PANGO}")
        endif()
    endif()

    if(NOT sdk AND NOT source)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(PANGO QUIET IMPORTED_TARGET pangocairo>=1.50 harfbuzz)
            if(TARGET PkgConfig::PANGO)
                target_link_libraries(ladybyte-pangocairo INTERFACE PkgConfig::PANGO)
                return()
            endif()
        endif()
    endif()

    if(WIN32)
        if(source AND NOT EXISTS "${source}/meson.build")
            message(FATAL_ERROR "Expected Pango sources at ${source}/meson.build")
        endif()
        if(NOT sdk AND NOT source)
            find_path(installed_pango pango/pangocairo.h PATH_SUFFIXES pango-1.0 NO_CACHE)
            if(NOT installed_pango AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
                message(FATAL_ERROR
                    "PangoCairo was not found for 32-bit MSVC (${CMAKE_CXX_COMPILER}). "
                    "The automatic Windows SDK requires x64. For Ninja, open the x64 "
                    "Native Tools Command Prompt and configure a new build directory "
                    "with -B build/sdk-x64. The current cache retains the 32-bit compiler. "
                    "For a 32-bit target, supply a matching SDK with -DLADYBYTE_PANGO_ROOT=<prefix>.")
            endif()
            if(NOT installed_pango AND MSVC AND NOT CMAKE_CROSSCOMPILING AND
               (CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X64|AMD64)$" OR
                CMAKE_VS_PLATFORM_NAME STREQUAL "x64" OR
                (NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID AND CMAKE_SIZEOF_VOID_P EQUAL 8
                 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$")))
                include(FetchContent)
                FetchContent_Declare(ladybyte_gvsbuild
                    URL https://github.com/wingtk/gvsbuild/releases/download/2026.12.0/GTK4_Gvsbuild_2026.12.0_x64.zip
                    URL_HASH SHA256=f79c14dd320d1afd62baf2652d62ee96a589a418b43ed4f3772c70fc9df92610)
                FetchContent_MakeAvailable(ladybyte_gvsbuild)
                set(sdk "${ladybyte_gvsbuild_SOURCE_DIR}")
                FetchContent_Declare(ladybyte_pango
                    URL https://download.gnome.org/sources/pango/1.56/pango-1.56.4.tar.xz
                    URL_HASH SHA256=17065e2fcc5f5a5bdbffc884c956bfc7c451a96e8c4fb2f8ad837c6413cb5a01)
                FetchContent_MakeAvailable(ladybyte_pango)
                set(source "${ladybyte_pango_SOURCE_DIR}")
            endif()
        endif()

        if(sdk)
            if(NOT IS_DIRECTORY "${sdk}/lib")
                message(FATAL_ERROR "Expected a Windows SDK prefix containing ${sdk}/lib")
            endif()
            set(search_lib PATHS "${sdk}/lib" NO_DEFAULT_PATH)
            set(search PATHS "${sdk}/include" "${sdk}" NO_DEFAULT_PATH)
        endif()
        if(source)
            find_program(LADYBYTE_MESON meson REQUIRED)
            string(SHA256 key "${source}|${sdk}")
            string(SUBSTRING "${key}" 0 10 key)
            set(prefix "${CMAKE_BINARY_DIR}/_deps/pango-${key}/install")
            set(work "${CMAKE_BINARY_DIR}/_deps/pango-${key}/build")
            set(environment "${CMAKE_COMMAND}" -E env)
            if(sdk)
                list(APPEND environment --modify "PATH=path_list_prepend:${sdk}/bin"
                    "PKG_CONFIG_PATH=${sdk}/lib/pkgconfig")
            endif()
            if(MSVC)
                set(vsenv --vsenv)
            endif()
            # Install before discovery so generated headers and import libraries exist.
            execute_process(COMMAND ${environment} "${LADYBYTE_MESON}" setup --reconfigure
                "${work}" "${source}" ${vsenv} --wrap-mode=nodownload
                "--prefix=${prefix}" --libdir=lib --buildtype=release
                -Dcairo=enabled -Dfontconfig=enabled -Dintrospection=disabled
                -Dbuild-testsuite=false -Dbuild-examples=false
                COMMAND_ERROR_IS_FATAL ANY)
            execute_process(COMMAND ${environment} "${LADYBYTE_MESON}" install -C "${work}"
                COMMAND_ERROR_IS_FATAL ANY)
            set(pango_lib PATHS "${prefix}/lib" NO_DEFAULT_PATH)
            set(pango_search PATHS "${prefix}/include" NO_DEFAULT_PATH)
        else()
            set(pango_search ${search})
            set(pango_lib ${search_lib})
        endif()
    endif()
    find_path(PANGO_INCLUDE_DIR pango/pangocairo.h PATH_SUFFIXES pango-1.0 ${pango_search} NO_CACHE REQUIRED)
    find_path(CAIRO_INCLUDE_DIR cairo.h PATH_SUFFIXES cairo ${search} NO_CACHE REQUIRED)
    find_path(GLIB_INCLUDE_DIR glib.h PATH_SUFFIXES glib-2.0 ${search} NO_CACHE REQUIRED)
    find_path(GLIB_CONFIG_INCLUDE_DIR glibconfig.h
        PATH_SUFFIXES lib/glib-2.0/include lib64/glib-2.0/include
                      lib/${CMAKE_LIBRARY_ARCHITECTURE}/glib-2.0/include ${search} NO_CACHE REQUIRED)
    find_path(HARFBUZZ_INCLUDE_DIR hb.h PATH_SUFFIXES harfbuzz ${search} NO_CACHE REQUIRED)
    find_library(PANGOCAIRO_LIBRARY NAMES pangocairo-1.0 pangocairo ${pango_lib} NO_CACHE REQUIRED)
    find_library(PANGO_LIBRARY NAMES pango-1.0 pango ${pango_lib} NO_CACHE REQUIRED)
    find_library(CAIRO_LIBRARY NAMES cairo cairo-2 ${search_lib} NO_CACHE REQUIRED)
    find_library(GOBJECT_LIBRARY NAMES gobject-2.0 gobject ${search_lib} NO_CACHE REQUIRED)
    find_library(GLIB_LIBRARY NAMES glib-2.0 glib ${search_lib} NO_CACHE REQUIRED)
    find_library(HARFBUZZ_LIBRARY NAMES harfbuzz ${search_lib} NO_CACHE REQUIRED)
    if(WIN32)
        get_filename_component(sdk_bin "${PANGO_INCLUDE_DIR}/../../bin" ABSOLUTE)
        if(IS_DIRECTORY "${sdk_bin}")
            set_property(TARGET ladybyte-pangocairo PROPERTY LADYBYTE_RUNTIME_DIR "${sdk_bin}")
            if(source AND sdk)
                set_property(TARGET ladybyte-pangocairo APPEND PROPERTY LADYBYTE_RUNTIME_DIR "${sdk}/bin")
            endif()
        endif()
    endif()
    target_include_directories(ladybyte-pangocairo SYSTEM INTERFACE
        "${PANGO_INCLUDE_DIR}" "${CAIRO_INCLUDE_DIR}" "${GLIB_INCLUDE_DIR}"
        "${GLIB_CONFIG_INCLUDE_DIR}" "${HARFBUZZ_INCLUDE_DIR}")
    target_link_libraries(ladybyte-pangocairo INTERFACE
        "${PANGOCAIRO_LIBRARY}" "${PANGO_LIBRARY}" "${CAIRO_LIBRARY}"
        "${GOBJECT_LIBRARY}" "${GLIB_LIBRARY}" "${HARFBUZZ_LIBRARY}")
endblock()
