cmake_minimum_required(VERSION 4.0)

project(LadybyteApplication
    VERSION 0.1.0
    DESCRIPTION "Ladybyte application"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(NOT TARGET ladybyte::graphics)
    add_subdirectory(../graphics "${CMAKE_CURRENT_BINARY_DIR}/graphics")
endif()

if(NOT TARGET ladybyte::ui)
    add_subdirectory(../ui "${CMAKE_CURRENT_BINARY_DIR}/ui")
endif()

find_package(libuv CONFIG QUIET)
if(TARGET uv)
    set(ladybyte_uv uv)
elseif(TARGET uv_a)
    set(ladybyte_uv uv_a)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBUV QUIET IMPORTED_TARGET libuv)
    endif()
    if(TARGET PkgConfig::LIBUV)
        set(ladybyte_uv PkgConfig::LIBUV)
    else()
        include(FetchContent)
        set(LIBUV_BUILD_TESTS OFF)
        set(LIBUV_BUILD_BENCH OFF)
        FetchContent_Declare(libuv
            GIT_REPOSITORY https://github.com/libuv/libuv.git
            GIT_TAG v1.51.0
            GIT_SHALLOW TRUE
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(libuv)
        set(ladybyte_uv uv_a)
    endif()
endif()

add_library(ladybyte-application src/application.cc src/event_loop.cc)
add_library(ladybyte::application ALIAS ladybyte-application)

target_sources(ladybyte-application PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/application.h
    include/ladybyte/event_loop.h
)

set_target_properties(ladybyte-application PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME application
    OUTPUT_NAME lb_application
)

generate_export_header(ladybyte-application
    EXPORT_MACRO_NAME LB_APPLICATION_API
    STATIC_DEFINE LB_APPLICATION_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/application/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-application PUBLIC LB_APPLICATION_STATIC)
endif()

target_compile_features(ladybyte-application PUBLIC cxx_std_23)
target_include_directories(ladybyte-application PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(ladybyte-application PUBLIC ladybyte::graphics ladybyte::ui PRIVATE SDL3::SDL3 ${ladybyte_uv})

if(PROJECT_IS_TOP_LEVEL OR CMAKE_SOURCE_DIR STREQUAL Ladybyte_SOURCE_DIR)
    add_executable(ladybyte-declarative examples/declarative.cc)
    target_link_libraries(ladybyte-declarative PRIVATE ladybyte::application)
    add_executable(ladybyte-desktop examples/desktop.cc)
    target_link_libraries(ladybyte-desktop PRIVATE ladybyte::application)
endif()

if(BUILD_TESTING)
    add_executable(ladybyte-application-tests tests/application.cc)
    target_link_libraries(ladybyte-application-tests PRIVATE
        ladybyte::application Catch2::Catch2WithMain SDL3::SDL3)
    catch_discover_tests(ladybyte-application-tests TEST_PREFIX "application.")
endif()
