cmake_minimum_required(VERSION 4.0)
project(LadybyteAppKit LANGUAGES C CXX OBJCXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Use ladybyte build --platform mac --backend appkit on macOS")
endif()
set(modules "${CMAKE_CURRENT_SOURCE_DIR}/..")
include(GenerateExportHeader)
# Foundation resolves the same Application Support/Ladybyte/<app-id>
# directory as the SDL-backed Mac host, without linking SDL.
add_library(appkit-files STATIC "${modules}/platform/src/files/file.cc"
    "${modules}/platform/src/files/file_ios.mm")
target_compile_features(appkit-files PUBLIC cxx_std_23)
set_target_properties(appkit-files PROPERTIES OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON)
target_compile_options(appkit-files PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_include_directories(appkit-files PUBLIC "${modules}/platform/include" "${modules}/core/include"
    "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(appkit-files PUBLIC LB_PLATFORM_STATIC)
generate_export_header(appkit-files EXPORT_MACRO_NAME LB_PLATFORM_API STATIC_DEFINE LB_PLATFORM_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/ladybyte/platform/export.h")
target_link_libraries(appkit-files PUBLIC "-framework Foundation")
set(BUILD_TESTING OFF)
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(../storage "${CMAKE_CURRENT_BINARY_DIR}/storage")
add_library(appkit-events STATIC
    "${modules}/core/src/events/event.cc"
    "${modules}/core/src/events/event_bus.cc"
    "${modules}/core/src/events/event_connection.cc"
    "${modules}/core/src/events/event_dispatcher.cc")
target_compile_features(appkit-events PUBLIC cxx_std_23)
generate_export_header(appkit-events EXPORT_MACRO_NAME LB_CORE_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/ladybyte/core/export.h")
target_include_directories(appkit-events PUBLIC "${modules}/core/include" "${CMAKE_CURRENT_BINARY_DIR}")

function(ladybyte_appkit_css)
    set(BUILD_TESTING OFF)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("../css" "${CMAKE_CURRENT_BINARY_DIR}/css")
endfunction()
ladybyte_appkit_css()
# The existing Apple style cascade is portable C++; no UIKit or SDL is linked.
add_library(ladybyte-appkit STATIC bridge.mm appkit_editor.mm appkit_dropdown.mm appkit_spinbox.mm "../ios/style_tree.cc" "../ui/src/css_values.cc"
    "${modules}/ui/portable/imperative.cc" "${modules}/ui/portable/declarative.cc")
add_library(ladybyte::ui ALIAS ladybyte-appkit)
include("../ui/portable/PortableDrawing.cmake")
ladybyte_portable_drawing(ladybyte-appkit)
target_compile_features(ladybyte-appkit PUBLIC cxx_std_23)
set_target_properties(ladybyte-appkit PROPERTIES OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON)
target_compile_options(ladybyte-appkit PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_compile_definitions(ladybyte-appkit PUBLIC LB_UI_APPKIT)
target_include_directories(ladybyte-appkit PUBLIC "${modules}/ui/include" PRIVATE "${modules}/graphics/include")
target_link_libraries(ladybyte-appkit PUBLIC appkit-events "-framework AppKit" "-framework Foundation"
    PRIVATE ladybyte::css "-framework IOKit" "-framework CoreFoundation" "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreText" "-framework UniformTypeIdentifiers" "-framework Network")
add_executable(${app} MACOSX_BUNDLE main.mm)
set_target_properties(${app} PROPERTIES CXX_STANDARD 23 OBJCXX_STANDARD 23
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
target_compile_definitions(${app} PRIVATE LB_PROJECT=project_${app})
target_compile_options(${app} PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(${app} PRIVATE ladybyte::ui ladybyte::storage)
include("${modules}/ui/portable/AppleSources.cmake")
ladybyte_apple_ui_sources(${app})
