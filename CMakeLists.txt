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

# --- Modules ---
add_subdirectory(modules/platform)
