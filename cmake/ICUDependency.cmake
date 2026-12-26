if(WIN32 AND MSVC AND CMAKE_HOST_WIN32 AND NOT CMAKE_CROSSCOMPILING)
    include("${CMAKE_CURRENT_LIST_DIR}/WindowsDependencies.cmake")
    ladybyte_windows_dependency_root(lb_icu_root icu)
    find_path(lb_icu_include unicode/utypes.h PATHS "${lb_icu_root}/include"
        NO_DEFAULT_PATH NO_CACHE REQUIRED)
    # Gvsbuild's ICU recipe installs Win32 or x64 import libraries into lib.
    set(icu_suffix "")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(icu_suffix d)
    endif()
    find_library(lb_icu_uc NAMES icuuc${icu_suffix} icuuc PATHS "${lb_icu_root}/lib"
        NO_DEFAULT_PATH NO_CACHE REQUIRED)
    find_library(lb_icu_i18n NAMES icuin${icu_suffix} icuin PATHS "${lb_icu_root}/lib"
        NO_DEFAULT_PATH NO_CACHE REQUIRED)
    find_library(lb_icu_data NAMES icudt PATHS "${lb_icu_root}/lib"
        NO_DEFAULT_PATH NO_CACHE REQUIRED)
    ladybyte_windows_verify_link(LADYBYTE_ICU_LINKS
        [=[#include <unicode/ucol.h>
#if U_ICU_VERSION_MAJOR_NUM < 73
#error ICU 73 or newer is required
#endif
int main() { UErrorCode status = U_ZERO_ERROR; auto* col = ucol_open("en", &status); ucol_close(col); return U_FAILURE(status); }]=]
        "${lb_icu_include}" "${lb_icu_i18n};${lb_icu_uc};${lb_icu_data}")
    foreach(component IN ITEMS uc i18n data)
        if(NOT TARGET ICU::${component})
            add_library(ICU::${component} UNKNOWN IMPORTED GLOBAL)
            set_target_properties(ICU::${component} PROPERTIES
                IMPORTED_LOCATION "${lb_icu_${component}}"
                INTERFACE_INCLUDE_DIRECTORIES "${lb_icu_include}"
                LADYBYTE_RUNTIME_DIR "${lb_icu_root}/bin")
        endif()
    endforeach()
    set_property(TARGET ICU::uc APPEND PROPERTY INTERFACE_LINK_LIBRARIES ICU::data)
    set_property(TARGET ICU::i18n APPEND PROPERTY INTERFACE_LINK_LIBRARIES ICU::uc)
    return()
endif()

# Homebrew's ICU formula is keg-only, so FindICU may see version metadata
# through pkg-config while missing the component libraries. Point its
# normal search at the active formula when no explicit root was supplied.
if(APPLE AND NOT ICU_ROOT AND "$ENV{ICU_ROOT}" STREQUAL "")
    find_program(ladybyte_brew brew)
    if(ladybyte_brew)
        execute_process(
            COMMAND "${ladybyte_brew}" --prefix icu4c
            RESULT_VARIABLE ladybyte_brew_icu_result
            OUTPUT_VARIABLE ladybyte_brew_icu_prefix
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        if(ladybyte_brew_icu_result EQUAL 0 AND EXISTS "${ladybyte_brew_icu_prefix}/include/unicode/utypes.h")
            set(ICU_ROOT "${ladybyte_brew_icu_prefix}")
        endif()
    endif()
endif()
find_package(ICU 73 REQUIRED COMPONENTS uc i18n data)
