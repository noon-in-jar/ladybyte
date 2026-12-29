include(../../cmake/FreetypeDependency.cmake)
include(../../cmake/PangoDependency.cmake)
add_library(ladybyte-assets STATIC src/assets.cc src/application_resources.cc)
add_library(ladybyte::assets ALIAS ladybyte-assets)
set_target_properties(ladybyte-assets PROPERTIES OUTPUT_NAME lb_assets POSITION_INDEPENDENT_CODE ON)
target_include_directories(ladybyte-assets PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(ladybyte-assets PUBLIC ladybyte::resources ladybyte::graphics ladybyte::ui
    ladybyte::css
    PRIVATE
    $<BUILD_INTERFACE:SDL3::SDL3> $<INSTALL_INTERFACE:LadybyteDeps::sdl>
    $<BUILD_INTERFACE:Freetype::Freetype> $<INSTALL_INTERFACE:LadybyteDeps::freetype>
    $<BUILD_INTERFACE:ladybyte-pangocairo> $<INSTALL_INTERFACE:LadybyteDeps::pango>)
if(BUILD_TESTING)
    add_executable(ladybyte-assets-tests tests/assets.cc)
    target_link_libraries(ladybyte-assets-tests PRIVATE ladybyte::assets Catch2::Catch2WithMain ladybyte-pangocairo)
    find_file(LADYBYTE_TEST_FONT NAMES DejaVuSans.ttf AdwaitaSans-Regular.ttf
        PATHS /usr/share/fonts PATH_SUFFIXES truetype/dejavu TTF Adwaita)
    if(LADYBYTE_TEST_FONT)
        target_compile_definitions(ladybyte-assets-tests PRIVATE TEST_FONT="${LADYBYTE_TEST_FONT}")
    endif()
    catch_discover_tests(ladybyte-assets-tests TEST_PREFIX "assets.")
endif()
