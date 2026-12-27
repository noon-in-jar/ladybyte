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

if(NOT TARGET ladybyte::text)
    add_subdirectory(../text "${CMAKE_CURRENT_BINARY_DIR}/text")
endif()
include(Drawing.cmake)
include(../../cmake/PangoDependency.cmake)
add_library(ladybyte-graphics src/backends/sdl3/surface.cc src/backends/cairo/renderer.cc src/backends/cairo/png.cc)
target_include_directories(ladybyte-graphics PRIVATE ../text/src)
add_library(ladybyte::graphics ALIAS ladybyte-graphics)

target_sources(ladybyte-graphics PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/graphics.h
    include/ladybyte/graphics/canvas.h
    include/ladybyte/graphics/color.h
    include/ladybyte/graphics/image.h
    include/ladybyte/graphics/png.h
    include/ladybyte/graphics/renderer.h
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
)
target_link_libraries(ladybyte-graphics PUBLIC ladybyte::platform ladybyte::drawing
    PRIVATE
    $<BUILD_INTERFACE:ladybyte-pangocairo> $<INSTALL_INTERFACE:LadybyteDeps::pango>
    $<BUILD_INTERFACE:SDL3::SDL3> $<INSTALL_INTERFACE:LadybyteDeps::sdl>)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
