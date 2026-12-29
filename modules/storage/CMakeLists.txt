cmake_minimum_required(VERSION 4.0)
project(LadybyteStorage LANGUAGES C CXX)

include(FetchContent)
include(GenerateExportHeader)
# The SDK ships the exact amalgamation as source for cross-compilation.
# A source checkout downloads the same verified public-domain release.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sqlite/sqlite3.c")
    set(sqlite_source "${CMAKE_CURRENT_SOURCE_DIR}/sqlite")
else()
    FetchContent_Declare(ladybyte_sqlite
        URL https://www3.sqlite.org/2026/sqlite-amalgamation-3550000.zip
            https://sqlite.org/2026/sqlite-amalgamation-3550000.zip
        URL_HASH SHA256=c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(ladybyte_sqlite)
    set(sqlite_source "${ladybyte_sqlite_SOURCE_DIR}")
endif()
set(LADYBYTE_SQLITE_SOURCE "${sqlite_source}" CACHE INTERNAL "SQLite amalgamation directory")
add_library(ladybyte-storage src/database.cc "${sqlite_source}/sqlite3.c")
add_library(ladybyte::storage ALIAS ladybyte-storage)
set_target_properties(ladybyte-storage PROPERTIES POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME lb_storage EXPORT_NAME storage C_VISIBILITY_PRESET hidden)
target_compile_features(ladybyte-storage PUBLIC cxx_std_23)
target_include_directories(ladybyte-storage PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    PRIVATE "${sqlite_source}" "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_sources(ladybyte-storage PUBLIC FILE_SET HEADERS BASE_DIRS include
    FILES include/ladybyte/storage.h)
generate_export_header(ladybyte-storage EXPORT_MACRO_NAME LB_STORAGE_API
    STATIC_DEFINE LB_STORAGE_STATIC EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/storage/export.h")
if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-storage PUBLIC LB_STORAGE_STATIC)
endif()
# Avoid optional dynamically loaded extensions and enable portable full-text
# search. Disable double-quoted string literals and shared-cache mode.
target_compile_definitions(ladybyte-storage PRIVATE
    SQLITE_OMIT_LOAD_EXTENSION SQLITE_OMIT_SHARED_CACHE SQLITE_DQS=0 SQLITE_ENABLE_FTS5)
if(EMSCRIPTEN)
    target_compile_definitions(ladybyte-storage PRIVATE SQLITE_THREADSAFE=0 SQLITE_TEMP_STORE=3 SQLITE_OMIT_WAL)
    target_sources(ladybyte-storage PRIVATE src/web.cc)
    target_compile_options(ladybyte-storage PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fwasm-exceptions>")
else()
    target_sources(ladybyte-storage PRIVATE src/native.cc)
    if(TARGET ladybyte::platform)
        target_link_libraries(ladybyte-storage PRIVATE ladybyte::platform)
    elseif(TARGET ios-files)
        target_link_libraries(ladybyte-storage PRIVATE ios-files)
    elseif(TARGET appkit-files)
        target_link_libraries(ladybyte-storage PRIVATE appkit-files)
    else()
        message(FATAL_ERROR "User storage requires a native standard-directory provider")
    endif()
    if(UNIX)
        find_package(Threads REQUIRED)
        target_link_libraries(ladybyte-storage PRIVATE Threads::Threads m)
    endif()
endif()
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET Catch2::Catch2WithMain)
    add_executable(ladybyte-storage-tests tests/database.cc)
    target_link_libraries(ladybyte-storage-tests PRIVATE ladybyte::storage ladybyte::platform Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-storage-tests TEST_PREFIX "storage.")
endif()
