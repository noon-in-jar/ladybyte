cmake_minimum_required(VERSION 4.0)
project(LadybytePortableUITests LANGUAGES C CXX)
include(CTest)
include(GenerateExportHeader)
get_filename_component(modules "../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_library(portable-events STATIC
    "${modules}/core/src/events/event.cc"
    "${modules}/core/src/events/event_bus.cc"
    "${modules}/core/src/events/event_connection.cc"
    "${modules}/core/src/events/event_dispatcher.cc")
target_compile_features(portable-events PUBLIC cxx_std_23)
generate_export_header(portable-events EXPORT_MACRO_NAME LB_CORE_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/ladybyte/core/export.h")
target_include_directories(portable-events PUBLIC "${modules}/core/include" "${CMAKE_CURRENT_BINARY_DIR}")
find_program(LBX_HOST_COMPILER NAMES lbxc NO_CMAKE_FIND_ROOT_PATH REQUIRED)
set(forms)
foreach(name IN ITEMS basic_form toggle_form text_form range_form selection_form semantic_form document_head document_elements scoped_form semantic_list_form canvas_form image_form)
    set(form "${CMAKE_CURRENT_BINARY_DIR}/${name}.h")
    add_custom_command(OUTPUT "${form}"
        COMMAND "${LBX_HOST_COMPILER}" "${modules}/ui/tests/${name}.lbxh" --profile ladybyte --defer-conditional -o "${form}"
        DEPENDS "${LBX_HOST_COMPILER}" "${modules}/ui/tests/${name}.lbxh" VERBATIM)
    list(APPEND forms "${form}")
endforeach()
function(test_css)
    set(BUILD_TESTING OFF)
    add_subdirectory("${modules}/css" "${CMAKE_CURRENT_BINARY_DIR}/css")
endfunction()
test_css()
add_executable(portable-ui-tests portable.cc ../imperative.cc ../declarative.cc
    "${modules}/ui/src/css_values.cc" "${modules}/ios/style_tree.cc" ${forms})
include("../PortableDrawing.cmake")
ladybyte_portable_drawing(portable-ui-tests)
target_compile_features(portable-ui-tests PRIVATE cxx_std_23)
option(LADYBYTE_TEST_APPKIT "Exercise the initial AppKit portable UI slice" OFF)
if(LADYBYTE_TEST_APPKIT)
    target_compile_definitions(portable-ui-tests PRIVATE LB_UI_APPKIT)
else()
    target_compile_definitions(portable-ui-tests PRIVATE LB_UI_IOS)
endif()
target_include_directories(portable-ui-tests PRIVATE "${modules}/ui/include" "${modules}/graphics/include" "${CMAKE_CURRENT_BINARY_DIR}")
find_package(glm CONFIG REQUIRED)
target_link_libraries(portable-ui-tests PRIVATE portable-events ladybyte::css glm::glm)
add_test(NAME portable.ui.lifecycle COMMAND portable-ui-tests)
