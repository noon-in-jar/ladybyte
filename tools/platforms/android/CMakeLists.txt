cmake_minimum_required(VERSION 4.0)
project(@NAME@Android LANGUAGES C CXX)
if(NOT ANDROID)
    message(FATAL_ERROR "Use ladybyte configure --platform android to select the Android NDK")
endif()
# The root project owns all UI code, widgets, resources and LBX sources.
# The CLI configures it directly in an ABI-specific build directory.
add_subdirectory("../.." "${CMAKE_CURRENT_BINARY_DIR}/application")
