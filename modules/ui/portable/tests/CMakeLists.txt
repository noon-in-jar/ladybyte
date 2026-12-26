cmake_minimum_required(VERSION 4.0)
project(LadybytePortableUITests LANGUAGES CXX)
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
foreach(name IN ITEMS basic_form toggle_form text_form range_form selection_form)
    set(form "${CMAKE_CURRENT_BINARY_DIR}/${name}.h")
    add_custom_command(OUTPUT "${form}"
        COMMAND "${LBX_HOST_COMPILER}" "${modules}/ui/tests/${name}.lbxh" --profile ladybyte --defer-conditional -o "${form}"
        DEPENDS "${LBX_HOST_COMPILER}" "${modules}/ui/tests/${name}.lbxh" VERBATIM)
    list(APPEND forms "${form}")
endforeach()
add_executable(portable-ui-tests portable.cc ../imperative.cc ../declarative.cc ${forms})
target_compile_features(portable-ui-tests PRIVATE cxx_std_23)
target_compile_definitions(portable-ui-tests PRIVATE LB_UI_IOS)
target_include_directories(portable-ui-tests PRIVATE "${modules}/ui/include" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(portable-ui-tests PRIVATE portable-events)
add_test(NAME portable.ui.lifecycle COMMAND portable-ui-tests)
