if(ANDROID)
    if(NOT TARGET Freetype::Freetype)
        include("${CMAKE_CURRENT_LIST_DIR}/AndroidDependencies.cmake")
        add_library(ladybyte-android-freetype INTERFACE)
        ladybyte_android_pkg(ladybyte-android-freetype ANDROID_FREETYPE freetype2)
        add_library(Freetype::Freetype ALIAS ladybyte-android-freetype)
    endif()
    return()
endif()
if(WIN32 AND MSVC AND CMAKE_HOST_WIN32 AND NOT CMAKE_CROSSCOMPILING)
    if(NOT TARGET Freetype::Freetype)
        include("${CMAKE_CURRENT_LIST_DIR}/WindowsDependencies.cmake")
        ladybyte_windows_dependency_root(lb_ft_root)
        find_path(lb_ft_include ft2build.h PATHS "${lb_ft_root}/include/freetype2" "${lb_ft_root}/include"
            NO_DEFAULT_PATH NO_CACHE REQUIRED)
        find_library(lb_ft_library NAMES freetype freetype2 PATHS "${lb_ft_root}/lib"
            NO_DEFAULT_PATH NO_CACHE REQUIRED)
        ladybyte_windows_verify_link(LADYBYTE_FREETYPE_LINKS
            "#include <ft2build.h>
#include FT_FREETYPE_H
int main() { FT_Library library{}; return FT_Init_FreeType(&library); }"
            "${lb_ft_include}" "${lb_ft_library}")
        add_library(Freetype::Freetype UNKNOWN IMPORTED GLOBAL)
        set_target_properties(Freetype::Freetype PROPERTIES IMPORTED_LOCATION "${lb_ft_library}"
            INTERFACE_INCLUDE_DIRECTORIES "${lb_ft_include}" LADYBYTE_RUNTIME_DIR "${lb_ft_root}/bin")
    endif()
    return()
endif()

find_package(Freetype QUIET)
if(NOT TARGET Freetype::Freetype)
    include(FetchContent)
    # FreeType's older CMake policy baseline otherwise ignores this local option.
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(FT_DISABLE_HARFBUZZ ON)
    FetchContent_Declare(freetype
        GIT_REPOSITORY https://github.com/freetype/freetype.git
        GIT_TAG VER-2-13-3
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(freetype)
    if(NOT TARGET Freetype::Freetype)
        add_library(Freetype::Freetype ALIAS freetype)
    endif()
endif()
