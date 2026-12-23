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
include(../../cmake/PangoDependency.cmake)
add_library(ladybyte-assets STATIC src/assets.cc)
add_library(ladybyte::assets ALIAS ladybyte-assets)
set_target_properties(ladybyte-assets PROPERTIES OUTPUT_NAME lb_assets POSITION_INDEPENDENT_CODE ON)
target_include_directories(ladybyte-assets PUBLIC include)
target_link_libraries(ladybyte-assets PUBLIC ladybyte::resources ladybyte::graphics ladybyte::ui
    ladybyte::css PRIVATE Freetype::Freetype ladybyte-pangocairo)
if(BUILD_TESTING)
    add_executable(ladybyte-assets-tests tests/assets.cc)
    target_link_libraries(ladybyte-assets-tests PRIVATE ladybyte::assets Catch2::Catch2WithMain)
    find_file(LADYBYTE_TEST_FONT NAMES DejaVuSans.ttf AdwaitaSans-Regular.ttf
        PATHS /usr/share/fonts PATH_SUFFIXES truetype/dejavu TTF Adwaita)
    if(LADYBYTE_TEST_FONT)
        target_compile_definitions(ladybyte-assets-tests PRIVATE TEST_FONT="${LADYBYTE_TEST_FONT}")
    endif()
    catch_discover_tests(ladybyte-assets-tests TEST_PREFIX "assets.")
endif()
