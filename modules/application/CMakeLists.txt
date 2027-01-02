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

include(../../cmake/LibuvDependency.cmake)
add_library(ladybyte-application src/application.cc src/event_loop.cc)
add_library(ladybyte::application ALIAS ladybyte-application)
target_sources(ladybyte-application PRIVATE src/splash.cc src/host_media.cc src/host_media.h src/host_forced_palette.h src/host_forced_palette_sampler.h src/host_output.cc src/host_output.h src/host_display_mode.h)
if(ANDROID)
    target_sources(ladybyte-application PRIVATE src/splash_android.cc src/host_media_android.cc)
elseif(WIN32)
    target_sources(ladybyte-application PRIVATE src/splash_windows.cc src/host_media_windows.cc src/host_output_windows.cc)
    target_link_libraries(ladybyte-application PRIVATE user32 gdi32 comctl32)
    if(MSVC)
        target_link_libraries(ladybyte-application PRIVATE runtimeobject)
    endif()
elseif(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    enable_language(OBJCXX)
    target_sources(ladybyte-application PRIVATE src/host_media_apple.mm)
    set_property(TARGET ladybyte-application PROPERTY OBJCXX_STANDARD 23)
    target_compile_options(ladybyte-application PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    target_link_libraries(ladybyte-application PRIVATE "-framework UIKit" "-framework GameController" "-framework Network")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJCXX)
    target_sources(ladybyte-application PRIVATE src/splash_macos.mm src/host_media_apple.mm)
    set_property(TARGET ladybyte-application PROPERTY OBJCXX_STANDARD 23)
    target_compile_options(ladybyte-application PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    target_link_libraries(ladybyte-application PRIVATE "-framework AppKit" "-framework IOKit" "-framework CoreGraphics" "-framework Network")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(ladybyte-application PRIVATE src/splash_linux.cc src/host_media_linux.cc src/host_media_portal.h src/host_media_x11.h src/host_output_x11.h)
    target_link_libraries(ladybyte-application PRIVATE ${CMAKE_DL_LIBS})
else()
    target_sources(ladybyte-application PRIVATE src/host_media_unknown.cc)
endif()
if(ANDROID OR WIN32 OR CMAKE_SYSTEM_NAME MATCHES "^(Darwin|Linux)$")
    target_compile_definitions(ladybyte-application PRIVATE LB_NATIVE_STARTUP=1)
endif()


target_sources(ladybyte-application PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/application.h
    include/ladybyte/application/splash.h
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
)
target_link_libraries(ladybyte-application PUBLIC ladybyte::graphics ladybyte::ui
    PRIVATE
    $<BUILD_INTERFACE:SDL3::SDL3> $<INSTALL_INTERFACE:LadybyteDeps::sdl>
    $<BUILD_INTERFACE:${ladybyte_uv}> $<INSTALL_INTERFACE:LadybyteDeps::uv>)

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
