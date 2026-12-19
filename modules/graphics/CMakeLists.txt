cmake_minimum_required(VERSION 4.0)

project(LadybyteGraphics
    VERSION 0.1.0
    DESCRIPTION "Ladybyte window surface rendering"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(NOT TARGET ladybyte::platform)
    add_subdirectory(../platform "${CMAKE_CURRENT_BINARY_DIR}/platform")
endif()

add_library(ladybyte-graphics src/backends/sdl3/surface.cc)
add_library(ladybyte::graphics ALIAS ladybyte-graphics)

target_sources(ladybyte-graphics PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/graphics.h
    include/ladybyte/graphics/surface.h
)

set_target_properties(ladybyte-graphics PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME graphics
    OUTPUT_NAME lb_graphics
)

generate_export_header(ladybyte-graphics
    EXPORT_MACRO_NAME LB_GRAPHICS_API
    STATIC_DEFINE LB_GRAPHICS_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/graphics/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-graphics PUBLIC LB_GRAPHICS_STATIC)
endif()

target_compile_features(ladybyte-graphics PUBLIC cxx_std_23)
target_include_directories(ladybyte-graphics PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(ladybyte-graphics PUBLIC ladybyte::platform PRIVATE SDL3::SDL3)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
