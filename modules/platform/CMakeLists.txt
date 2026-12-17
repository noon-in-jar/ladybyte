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

# --- Include CMake modules ---

## TODO: What if we want to install this library standalone?
include(cmake/SDL3-Dependecy.cmake)

# --- Library ---

## TODO: we also need to have shared target so we also need to add this feature.
add_library(ladybyte-platform STATIC)
add_library(ladybyte::platform ALIAS ladybyte-platform)

# --- Sources ---

target_sources(ladybyte-platform
    PRIVATE
    src/window.cc
)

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
    EXPORT_NAME lb_platform
)

# --- Link dependencies ---

target_link_libraries(
    ladybyte-platform
    PRIVATE
    SDL3::SDL3
)
