cmake_minimum_required(VERSION 4.0)

project(LadybyteAnimation
    VERSION 0.1.0
    DESCRIPTION "Ladybyte Animation"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

add_library(ladybyte-animation src/animation.cc)
add_library(ladybyte::animation ALIAS ladybyte-animation)

target_sources(ladybyte-animation PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/animation.h
)

set_target_properties(ladybyte-animation PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME animation
    OUTPUT_NAME lb_animation
)

generate_export_header(ladybyte-animation
    EXPORT_MACRO_NAME LB_ANIMATION_API
    STATIC_DEFINE LB_ANIMATION_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/animation/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-animation PUBLIC LB_ANIMATION_STATIC)
endif()

target_compile_features(ladybyte-animation PUBLIC cxx_std_23)
target_include_directories(ladybyte-animation PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(BUILD_TESTING)
    add_executable(ladybyte-animation-tests tests/animation.cc)
    target_link_libraries(ladybyte-animation-tests PRIVATE ladybyte::animation Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-animation-tests TEST_PREFIX "animation.")
endif()
