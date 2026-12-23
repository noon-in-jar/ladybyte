if(NOT (WIN32 AND MSVC AND MSVC_CXX_ARCHITECTURE_ID STREQUAL "x64"))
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
    return()
endif()

find_package(ICU 73 QUIET COMPONENTS uc i18n data)
if(ICU_FOUND)
    return()
endif()

include(FetchContent)
FetchContent_Declare(ladybyte_icu
    URL https://github.com/unicode-org/icu/releases/download/release-78.1/icu4c-78.1-Win64-MSVC2022.zip
    URL_HASH SHA256=7cdb80d49dddc74371788dcbd55907ae4ac2353db38bca74f10c0560f1bb8538)
FetchContent_MakeAvailable(ladybyte_icu)

# FindICU can cache individual Windows SDK libraries even when the package
# is incomplete. Use one matching set of headers, import libraries and DLLs.
function(ladybyte_import_icu component library)
    add_library(ICU::${component} SHARED IMPORTED)
    set_target_properties(ICU::${component} PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${ladybyte_icu_SOURCE_DIR}/include"
        IMPORTED_IMPLIB "${ladybyte_icu_SOURCE_DIR}/lib64/${library}.lib"
        IMPORTED_LOCATION "${ladybyte_icu_SOURCE_DIR}/bin64/${library}78.dll")
endfunction()

ladybyte_import_icu(uc icuuc)
ladybyte_import_icu(i18n icuin)
ladybyte_import_icu(data icudt)
message(STATUS "Ladybyte ICU runtime directory: ${ladybyte_icu_SOURCE_DIR}/bin64")
