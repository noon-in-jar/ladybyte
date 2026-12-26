cmake_minimum_required(VERSION 4.0)
project(LadybyteResources LANGUAGES CXX)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()
find_package(Threads REQUIRED)
include(FetchContent)
include(../../cmake/ZstdDependency.cmake)
add_library(ladybyte-resources src/vfs.cc src/package.cc src/manager.cc src/catalog.cc)
add_library(ladybyte::resources ALIAS ladybyte-resources)
set_target_properties(ladybyte-resources PROPERTIES OUTPUT_NAME lb_resources POSITION_INDEPENDENT_CODE ON)
target_compile_features(ladybyte-resources PUBLIC cxx_std_23)
target_include_directories(ladybyte-resources PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>")
target_link_libraries(ladybyte-resources
    PRIVATE
    $<BUILD_INTERFACE:${ladybyte_zstd}> $<INSTALL_INTERFACE:LadybyteDeps::zstd> Threads::Threads)
include(GenerateExportHeader)
generate_export_header(ladybyte-resources EXPORT_MACRO_NAME LB_RESOURCES_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/resources/export.h")
option(LADYBYTE_BUILD_LBPACK "Build the native package tool" ON)
if(LADYBYTE_BUILD_LBPACK AND NOT CMAKE_CROSSCOMPILING)
    find_package(tomlplusplus CONFIG QUIET)
    if(NOT TARGET tomlplusplus::tomlplusplus)
        FetchContent_Declare(tomlplusplus
            GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
            GIT_TAG v3.4.0
            GIT_SHALLOW TRUE
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(tomlplusplus)
    endif()
    add_executable(lbpack tools/lbpack.cc)
    target_link_libraries(lbpack PRIVATE ladybyte::resources tomlplusplus::tomlplusplus)
    install(TARGETS lbpack EXPORT LadybyteTargets)
endif()
include(cmake/LadybyteResources.cmake)

if(BUILD_TESTING AND TARGET lbpack)
    add_executable(ladybyte-resource-tests tests/resources.cc)
    target_link_libraries(ladybyte-resource-tests PRIVATE Catch2::Catch2WithMain)
    ladybyte_add_resources(TARGET ladybyte-resource-tests CONFIG tests/project/resources.toml NO_INSTALL)
    target_compile_definitions(ladybyte-resource-tests PRIVATE
        RESOURCE_DIR="${CMAKE_CURRENT_BINARY_DIR}/resources"
        SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/project/data")
    catch_discover_tests(ladybyte-resource-tests TEST_PREFIX "resources.")
    add_test(NAME resources.cli COMMAND "${CMAKE_COMMAND}" -DTOOL=$<TARGET_FILE:lbpack>
        -DPROJECT=${CMAKE_CURRENT_SOURCE_DIR}/tests/project -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake")
endif()
