cmake_minimum_required(VERSION 4.0)

project(LadybyteCss
    VERSION 0.1.0
    DESCRIPTION "Ladybyte CSS"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(NOT TARGET ladybyte::animation)
    add_subdirectory(../animation "${CMAKE_CURRENT_BINARY_DIR}/animation")
endif()

add_library(ladybyte-css src/timing.cc src/lexer.cc src/parser.cc src/scss.cc src/variables.cc src/layers.cc src/nesting.cc src/scope.cc src/property.cc src/property_value.cc src/property_dependencies.cc src/property_evaluation.cc src/media.cc src/supports.cc)
add_library(ladybyte::css ALIAS ladybyte-css)

target_link_libraries(ladybyte-css PUBLIC ladybyte::animation)
target_sources(ladybyte-css PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/css.h
    include/ladybyte/css/ast.h
    include/ladybyte/css/detail/number.h
    include/ladybyte/css/detail/color.h
    include/ladybyte/css/detail/color_value.h
    include/ladybyte/css/detail/color_space_conversion.h
    include/ladybyte/css/detail/color_interpolation.h
    include/ladybyte/css/detail/color_expression.h
    include/ladybyte/css/detail/length.h
    include/ladybyte/css/detail/math.h
    include/ladybyte/css/lexer.h
    include/ladybyte/css/media.h
    include/ladybyte/css/supports.h
    include/ladybyte/css/layers.h
    include/ladybyte/css/nesting.h
    include/ladybyte/css/scope.h
    include/ladybyte/css/property.h
    include/ladybyte/css/detail/property_value.h
    include/ladybyte/css/detail/property_dependencies.h
    include/ladybyte/css/detail/property_evaluation.h
    include/ladybyte/css/parser.h
    include/ladybyte/css/scss.h
    include/ladybyte/css/source_location.h
    include/ladybyte/css/variables.h
)

set_target_properties(ladybyte-css PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME css
    OUTPUT_NAME lb_css
)

generate_export_header(ladybyte-css
    EXPORT_MACRO_NAME LB_CSS_API
    STATIC_DEFINE LB_CSS_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/css/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-css PUBLIC LB_CSS_STATIC)
endif()

target_compile_features(ladybyte-css PUBLIC cxx_std_23)
target_include_directories(ladybyte-css PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
)

if(BUILD_TESTING)
    add_executable(ladybyte-css-tests tests/css.cc)
    target_link_libraries(ladybyte-css-tests PRIVATE ladybyte::css Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-css-tests TEST_PREFIX "css.")
    add_executable(ladybyte-css-media-reference tests/media-reference.cc)
    target_link_libraries(ladybyte-css-media-reference PRIVATE ladybyte::css)
    add_executable(ladybyte-css-supports-reference tests/supports-reference.cc)
    target_link_libraries(ladybyte-css-supports-reference PRIVATE ladybyte::css)
endif()
