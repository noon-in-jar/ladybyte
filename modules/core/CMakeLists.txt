cmake_minimum_required(VERSION 4.0)

project(ladybyte-core
    VERSION 0.1.0
    DESCRIPTION "Ladybyte core infrastructure"
    LANGUAGES C CXX
)

include(GenerateExportHeader)
include(cmake/GLMDependency.cmake)
# Report the real header directory before imported package targets leave
# this subdirectory's scope. InstallSDK uses it for cross-target sources.
ladybyte_glm_header_root(ladybyte_glm_include_dir)
if(NOT PROJECT_IS_TOP_LEVEL)
    set(LADYBYTE_GLM_INCLUDE_DIR "${ladybyte_glm_include_dir}" PARENT_SCOPE)
endif()

add_library(ladybyte-core
    src/events/event.cc
    src/events/event_bus.cc
    src/events/event_connection.cc
    src/events/event_dispatcher.cc
    src/events/event_connection_state.h
)
add_library(ladybyte::core ALIAS ladybyte-core)

set_target_properties(ladybyte-core PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME core
    OUTPUT_NAME lb_core
)

generate_export_header(ladybyte-core
    EXPORT_MACRO_NAME LB_CORE_API
    STATIC_DEFINE LB_CORE_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/core/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-core PUBLIC LB_CORE_STATIC)
endif()

target_link_libraries(ladybyte-core PUBLIC
    $<BUILD_INTERFACE:glm::glm> $<INSTALL_INTERFACE:LadybyteDeps::glm>)
target_compile_features(ladybyte-core PUBLIC cxx_std_23)
target_include_directories(ladybyte-core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
