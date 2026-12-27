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

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

# --- Internal dependency ---

if(NOT TARGET ladybyte::core)
    add_subdirectory(../core "${CMAKE_CURRENT_BINARY_DIR}/core")
endif()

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
    src/context_manager.cc
    src/backends/sdl3/clipboard.cc
    src/backends/sdl3/context.cc
    src/backends/sdl3/context.h
    src/backends/sdl3/events.cc
    src/files/file.cc
    src/backends/sdl3/window.cc
    src/backends/sdl3/decoration.cc
    src/backends/sdl3/window.h

    PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/platform.h
    include/ladybyte/platform/backend.h
    include/ladybyte/platform/clipboard.h
    include/ladybyte/platform/context.h
    include/ladybyte/platform/context_manager.h
    include/ladybyte/platform/error.h
    include/ladybyte/platform/events.h
    include/ladybyte/platform/file.h
    include/ladybyte/platform/window_rule.h
    include/ladybyte/platform/window_id.h
    include/ladybyte/platform/window.h
    include/ladybyte/platform/window_decoration.h
    include/ladybyte/platform/window_descriptor.h
)

# SDL provides the window/event backend. Standard file operations are
# shared, and iOS must resolve its sandbox through Foundation rather than
# using the desktop/unix fallback, even when SDL is the window backend.
if(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    enable_language(OBJCXX)
    target_sources(ladybyte-platform PRIVATE src/files/file_ios.mm)
    set_target_properties(ladybyte-platform PROPERTIES OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON)
    target_compile_options(ladybyte-platform PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    target_link_libraries(ladybyte-platform PRIVATE "-framework Foundation")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJCXX)
    target_sources(ladybyte-platform PRIVATE src/backends/sdl3/cocoa.mm src/backends/sdl3/file_cocoa.mm)
    set_target_properties(ladybyte-platform PROPERTIES OBJCXX_STANDARD 23)
    target_link_libraries(ladybyte-platform PRIVATE "-framework AppKit")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_sources(ladybyte-platform PRIVATE src/backends/sdl3/win32.cc src/backends/sdl3/file_native.cc)
    target_link_libraries(ladybyte-platform PRIVATE dwmapi user32 shell32 ole32)
else()
    target_sources(ladybyte-platform PRIVATE src/backends/sdl3/file_native.cc)
endif()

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
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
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
    EXPORT_NAME platform
    # This is the name that will be used when
    # exporting the target to a CMake package.
    OUTPUT_NAME lb_platform
    # This is the name that will be used when generating
    # the library file (e.g., liblb_platform.a or lb_platform.lib).
)

# --- Link dependencies ---

target_link_libraries(
    ladybyte-platform
    PUBLIC
    ladybyte::core
    PRIVATE
    $<BUILD_INTERFACE:SDL3::SDL3> $<INSTALL_INTERFACE:LadybyteDeps::sdl>
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
