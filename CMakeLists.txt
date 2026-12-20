cmake_minimum_required(VERSION 4.0)

project(Ladybyte LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Enable Clang Tidy ---
option(LADYBYTE_ENABLE_CLANG_TIDY "Enable clang-tidy static analysis" OFF)

if(LADYBYTE_ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)

    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}")
    set(CMAKE_OBJCXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}")
endif()

include(CTest)
if(BUILD_TESTING)
    include(cmake/Catch2Dependency.cmake)
endif()

# --- Modules ---
add_subdirectory(modules/core)
add_subdirectory(modules/css)
add_subdirectory(modules/platform)
add_subdirectory(modules/text)
add_subdirectory(modules/graphics)
add_subdirectory(modules/ui)
add_subdirectory(modules/application)

# --- Aggregate target ---
add_library(ladybyte INTERFACE)
add_library(ladybyte::ladybyte ALIAS ladybyte)

target_link_libraries(ladybyte INTERFACE
    ladybyte::core
    ladybyte::css
    ladybyte::platform
    ladybyte::graphics
    ladybyte::application
)

option(LADYBYTE_BUILD_DOCS "Enable the documentation target" OFF)
if(LADYBYTE_BUILD_DOCS)
    add_subdirectory(docs)
endif()
