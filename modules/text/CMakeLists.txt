cmake_minimum_required(VERSION 4.0)

project(LadybyteText
    VERSION 0.1.0
    DESCRIPTION "Ladybyte text"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(NOT TARGET ladybyte::core)
    add_subdirectory(../core "${CMAKE_CURRENT_BINARY_DIR}/core")
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(PANGO REQUIRED IMPORTED_TARGET pangocairo>=1.50 harfbuzz)
add_library(ladybyte-text src/text.cc src/editor.cc)
add_library(ladybyte::text ALIAS ladybyte-text)

target_sources(ladybyte-text PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/text.h
    include/ladybyte/text/editor.h
)

set_target_properties(ladybyte-text PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME text
    OUTPUT_NAME lb_text
)

generate_export_header(ladybyte-text
    EXPORT_MACRO_NAME LB_TEXT_API
    STATIC_DEFINE LB_TEXT_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/text/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-text PUBLIC LB_TEXT_STATIC)
endif()

target_compile_features(ladybyte-text PUBLIC cxx_std_23)
target_include_directories(ladybyte-text PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(ladybyte-text PUBLIC ladybyte::core PRIVATE PkgConfig::PANGO)
