cmake_minimum_required(VERSION 4.0)
project(LadybyteIOS LANGUAGES C CXX OBJCXX)
if(NOT IOS)
    message(FATAL_ERROR "Use ladybyte build --platform ios on macOS")
endif()
set(modules "${CMAKE_CURRENT_SOURCE_DIR}/..")
include(GenerateExportHeader)
add_library(ios-files STATIC
    "${modules}/platform/src/files/file.cc"
    "${modules}/platform/src/files/file_ios.mm")
target_compile_features(ios-files PUBLIC cxx_std_23)
set_target_properties(ios-files PROPERTIES CXX_STANDARD 23 OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON)
target_compile_options(ios-files PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_include_directories(ios-files PUBLIC "${modules}/platform/include" "${CMAKE_CURRENT_BINARY_DIR}"
    "${modules}/core/include")
target_compile_definitions(ios-files PUBLIC LB_PLATFORM_STATIC)
generate_export_header(ios-files EXPORT_MACRO_NAME LB_PLATFORM_API STATIC_DEFINE LB_PLATFORM_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/ladybyte/platform/export.h")
target_link_libraries(ios-files PUBLIC "-framework Foundation")
set(BUILD_TESTING OFF)
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(../storage "${CMAKE_CURRENT_BINARY_DIR}/storage")
add_library(ios-events STATIC
    "${modules}/core/src/events/event.cc"
    "${modules}/core/src/events/event_bus.cc"
    "${modules}/core/src/events/event_connection.cc"
    "${modules}/core/src/events/event_dispatcher.cc")
target_compile_features(ios-events PUBLIC cxx_std_23)
generate_export_header(ios-events EXPORT_MACRO_NAME LB_CORE_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/ladybyte/core/export.h")
target_include_directories(ios-events PUBLIC "${modules}/core/include" "${CMAKE_CURRENT_BINARY_DIR}")

# Cross-compile the existing dependency-free parser and animation values.
# Never link the desktop SDK's binary libraries into the mobile target.
function(ladybyte_ios_css)
    set(BUILD_TESTING OFF)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("../css" "${CMAKE_CURRENT_BINARY_DIR}/css")
endfunction()
ladybyte_ios_css()
string(REPLACE "-" "_" namespace "${app}")
add_library(ladybyte-ios STATIC bridge.mm uikit_editor.mm uikit_numeric.mm uikit_dropdown.mm uikit_style.mm style_tree.cc "../ui/src/css_values.cc"
    "${modules}/ui/portable/imperative.cc"
    "${modules}/ui/portable/declarative.cc")
add_library(ladybyte::ui ALIAS ladybyte-ios)
include("../ui/portable/PortableDrawing.cmake")
ladybyte_portable_drawing(ladybyte-ios)
target_compile_features(ladybyte-ios PUBLIC cxx_std_23)
set_target_properties(ladybyte-ios PROPERTIES OBJCXX_STANDARD 23 OBJCXX_STANDARD_REQUIRED ON)
target_compile_options(ladybyte-ios PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_compile_definitions(ladybyte-ios PUBLIC LB_UI_IOS)
target_include_directories(ladybyte-ios PUBLIC "${modules}/ui/include" PRIVATE "${modules}/graphics/include")
target_link_libraries(ladybyte-ios PUBLIC ios-events "-framework UIKit" "-framework Foundation"
    PRIVATE ladybyte::css "-framework GameController" "-framework CoreFoundation" "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreText" "-framework UniformTypeIdentifiers" "-framework Network")
add_executable(${app} MACOSX_BUNDLE main.mm)
set_target_properties(${app} PROPERTIES CXX_STANDARD 23 OBJCXX_STANDARD 23
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
target_compile_definitions(${app} PRIVATE LB_PROJECT=project_${namespace})
target_compile_options(${app} PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(${app} PRIVATE ladybyte::ui ios-files ladybyte::storage)
include("${modules}/ui/portable/AppleSources.cmake")
ladybyte_apple_ui_sources(${app})
