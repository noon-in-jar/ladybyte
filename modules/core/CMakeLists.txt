cmake_minimum_required(VERSION 4.0)

project(ladybyte-core
    VERSION 0.1.0
    DESCRIPTION "Ladybyte core infrastructure"
    LANGUAGES C CXX
)

add_library(ladybyte-core INTERFACE)
add_library(ladybyte::core ALIAS ladybyte-core)

target_compile_features(ladybyte-core
  INTERFACE cxx_std_23
)
target_include_directories(ladybyte-core
  INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include
)
