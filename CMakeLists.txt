cmake_minimum_required(VERSION 3.24)
project(ladybyte LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/Version.cmake)
message(STATUS "LadyByte ${LADYBYTE_VERSION}")
add_custom_target(ladybyte-version ALL
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/version.txt"
               "${CMAKE_CURRENT_BINARY_DIR}/generated/ladybyte_version.h"
    VERBATIM)

add_library(ladybyte INTERFACE)
foreach(module IN ITEMS core ui)
    add_library(ladybyte-${module} STATIC src/${module}.cpp)
    target_compile_features(ladybyte-${module} PUBLIC cxx_std_23)
    target_include_directories(ladybyte-${module} PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
    add_dependencies(ladybyte-${module} ladybyte-version)
    target_link_libraries(ladybyte INTERFACE ladybyte-${module})
endforeach()
target_include_directories(ladybyte-core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(testing)
    endif()
endif()
