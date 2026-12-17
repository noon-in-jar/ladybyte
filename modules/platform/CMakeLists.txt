cmake_minimum_required(VERSION 4.0)

project(LadybytePlatform
    VERSION 0.1.0
    DESCRIPTION "Ladybyte cross-platform system abstraction"
    LANGUAGES C CXX
)

# --- Options ---

## Download missing dependencies
option(
    LADYBYTE_PLATFORM_FETCH_DEPENDENCIES
    "Download missing dependencies"
    ON
)

option(
    BUILD_SHARED_LIBS
    "Build shared libraries by default"
    OFF
)

option(
    LADYBYTE_PLATFORM_BUILD_SHARED
    "Build Ladybyte Platform as a shared library"
    ${BUILD_SHARED_LIBS}
)

# --- Include CMake modules ---

## TODO: What if we want to install this library standalone?
include(GenerateExportHeader)
include(cmake/SDL3Dependency.cmake)

# --- Library ---

if(LADYBYTE_PLATFORM_BUILD_SHARED)
    add_library(ladybyte-platform SHARED)
else()
    add_library(ladybyte-platform STATIC)
endif()

add_library(ladybyte::platform ALIAS ladybyte-platform)

# --- Sources ---

target_sources(ladybyte-platform
    PRIVATE
    src/window.cc

    PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/platform.h
)

# --- Export Config ---

generate_export_header(ladybyte-platform
    EXPORT_MACRO_NAME LB_PLATFORM_API
    STATIC_DEFINE LB_PLATFORM_STATIC
    EXPORT_FILE_NAME
    "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/platform/export.h"
)

if(NOT LADYBYTE_PLATFORM_BUILD_SHARED)
    target_compile_definitions(ladybyte-platform
        PUBLIC
        LB_PLATFORM_STATIC
    )
endif()

# --- Include directories ---

target_include_directories(
    ladybyte-platform
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# --- Compiler options ---

target_compile_features(
    ladybyte-platform
    PUBLIC
    cxx_std_23
)

set_target_properties(
    ladybyte-platform
    PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME platform # This is the name that will be used when exporting the target to a CMake package.
    OUTPUT_NAME lb_platform # This is the name that will be used when generating the library file (e.g., liblb_platform.a or lb_platform.lib).
)

# --- Link dependencies ---

target_link_libraries(
    ladybyte-platform
    PRIVATE
    SDL3::SDL3
)
