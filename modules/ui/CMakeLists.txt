cmake_minimum_required(VERSION 4.0)

project(LadybyteUi
    VERSION 0.1.0
    DESCRIPTION "Ladybyte ui"
    LANGUAGES C CXX
)

include(GenerateExportHeader)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING)
        include(../../cmake/Catch2Dependency.cmake)
    endif()
endif()

if(NOT TARGET ladybyte::text)
    add_subdirectory(../text "${CMAKE_CURRENT_BINARY_DIR}/text")
endif()

if(NOT TARGET ladybyte::css)
    add_subdirectory(../css "${CMAKE_CURRENT_BINARY_DIR}/css")
endif()

include(../graphics/Drawing.cmake)
add_library(ladybyte-ui
    src/image.cc
    src/text_input.cc
    src/scroll_bar.cc
    src/tooltip.cc
    src/theme.cc
    src/element.cc
    src/panel.cc
    src/button.cc
    src/file_input.cc
    src/controls.cc
    src/combo_box.cc
    src/picker.cc
    src/focus_manager.cc
    src/navigation.cc
    src/router.cc
    src/context.cc
    src/style.cc
    src/css_values.cc
    src/transitions.cc
    src/overlay.cc
    src/menu/menu_bar.cpp
    src/menu/menu.cpp
    src/menu/menu_item.cpp
    src/menu/menu_popup.cpp
    src/menu/menu_controller.cpp
)
add_library(ladybyte::ui ALIAS ladybyte-ui)
# Declarative builders are header-only and use the same UI runtime.
add_library(ladybyte::ui_declarative ALIAS ladybyte-ui)

target_sources(ladybyte-ui PUBLIC
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
    include/ladybyte/ui.h
    include/ladybyte/ui/declarative.h
    include/ladybyte/ui/declarative/state.h
    include/ladybyte/ui/contract.h
    include/ladybyte/ui/theme_tokens.h
    include/ladybyte/ui/detail/css_values.h
    include/ladybyte/ui/detail/forced_colors.h
    include/ladybyte/ui/detail/font_metrics.h
    include/ladybyte/ui/detail/zero_text_projection.h
    include/ladybyte/ui/detail/layer_cascade.h
    include/ladybyte/ui/detail/registered_css.h
    include/ladybyte/ui/detail/media_css.h
    include/ladybyte/ui/detail/native_css_color.h
    include/ladybyte/ui/detail/native_css_scripting.h
    include/ladybyte/ui/detail/native_css_display.h
    include/ladybyte/ui/detail/rich_css.h
    include/ladybyte/ui/imperative_contract.h
    include/ladybyte/ui/startup.h
    include/ladybyte/ui/native_actions.h
    include/ladybyte/ui/text_control_model.h
    include/ladybyte/ui/viewport.h
    include/ladybyte/ui/layout_types.h
    include/ladybyte/ui/widget_types.h
    include/ladybyte/ui/widget_events.h
    include/ladybyte/ui/layout.h
    include/ladybyte/ui/text_input.h
    include/ladybyte/ui/scroll_bar.h
    include/ladybyte/ui/popup.h
    include/ladybyte/ui/dialog.h
    include/ladybyte/ui/tooltip.h
    include/ladybyte/ui/theme.h
    include/ladybyte/ui/input.h
    include/ladybyte/ui/element.h
    include/ladybyte/ui/panel.h
    include/ladybyte/ui/semantic.h
    include/ladybyte/ui/list.h
    include/ladybyte/ui/detail/list_marker.h
    include/ladybyte/ui/detail/table_grid.h
    include/ladybyte/ui/document.h
    include/ladybyte/ui/toolbar.h
    include/ladybyte/ui/label.h
    include/ladybyte/ui/canvas.h
    include/ladybyte/ui/image.h
    include/ladybyte/ui/image_model.h
    include/ladybyte/ui/picture_model.h
    include/ladybyte/ui/picture.h
    include/ladybyte/ui/button.h
    include/ladybyte/ui/file_input.h
    include/ladybyte/ui/file_selection.h
    include/ladybyte/ui/check_box.h
    include/ladybyte/ui/toggle_model.h
    include/ladybyte/ui/radio_button.h
    include/ladybyte/ui/switch.h
    include/ladybyte/ui/range_model.h
    include/ladybyte/ui/range.h
    include/ladybyte/ui/slider.h
    include/ladybyte/ui/progress_bar.h
    include/ladybyte/ui/spin_box.h
    include/ladybyte/ui/separator.h
    include/ladybyte/ui/combo_box.h
    include/ladybyte/ui/selection_model.h
    include/ladybyte/ui/options.h
    include/ladybyte/ui/detail/virtual_rows.h
    include/ladybyte/ui/detail/row_text.h
    include/ladybyte/ui/date_picker.h
    include/ladybyte/ui/color_picker.h
    include/ladybyte/ui/picker.h
    include/ladybyte/ui/select.h

    include/ladybyte/ui/focus_manager.h
    include/ladybyte/ui/navigation.h
    include/ladybyte/ui/context.h
    include/ladybyte/ui/style.h
    include/ladybyte/ui/overlay.h
    include/ladybyte/ui/overlay_contract.h
    include/ladybyte/ui/detail/portable_overlay.h
    include/ladybyte/ui/detail/overlay_projection.h
    include/ladybyte/ui/menu/menu_bar.h
    include/ladybyte/ui/menu/menu.h
    include/ladybyte/ui/menu/menu_item.h
    include/ladybyte/ui/menu/menu_popup.h
    include/ladybyte/ui/menu/menu_controller.h
    include/ladybyte/ui/menu/menu_events.h
    include/ladybyte/ui/menu/menu_item_type.h
)

set_target_properties(ladybyte-ui PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME ui
    OUTPUT_NAME lb_ui
)

generate_export_header(ladybyte-ui
    EXPORT_MACRO_NAME LB_UI_API
    STATIC_DEFINE LB_UI_STATIC
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/ui/export.h"
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(ladybyte-ui PUBLIC LB_UI_STATIC)
endif()

target_compile_features(ladybyte-ui PUBLIC cxx_std_23)
target_include_directories(ladybyte-ui PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
)
# The native public theme header includes the renderer-independent CSS
# color value type. Export its existing CSS dependency to SDK consumers.
target_link_libraries(ladybyte-ui PUBLIC ladybyte::drawing ladybyte::animation ladybyte::css)

if(BUILD_TESTING)
    add_executable(ladybyte-ui-contract-test tests/contract.cc)
    target_link_libraries(ladybyte-ui-contract-test PRIVATE ladybyte::ui)
    add_test(NAME ui.contract COMMAND ladybyte-ui-contract-test)
    add_executable(ladybyte-ui-tests tests/ui.cc tests/transitions.cc tests/navigation.cc tests/focus.cc tests/declarative.cc tests/controls.cc tests/imperative.cc tests/virtual_rows.cc)
    target_link_libraries(ladybyte-ui-tests PRIVATE ladybyte::ui ladybyte::css Catch2::Catch2WithMain)
    # Optional host compiler: compile the exact LBX fixture used by Web.
    set(LADYBYTE_TEST_LBXC "" CACHE FILEPATH "Native LBX compiler for shared UI regression tests")
    if(LADYBYTE_TEST_LBXC)
        set(canvas_form "${CMAKE_CURRENT_BINARY_DIR}/canvas-form/canvas_form.h")
        add_custom_command(OUTPUT "${canvas_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/canvas-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/canvas_form.lbxh"
                --profile ladybyte -o "${canvas_form}"
            DEPENDS tests/canvas_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/canvas_form.cc "${canvas_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/canvas-form")
        set(text_form "${CMAKE_CURRENT_BINARY_DIR}/text-form/text_form.h")
        add_custom_command(OUTPUT "${text_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/text-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/text_form.lbxh"
                --profile ladybyte -o "${text_form}"
            DEPENDS tests/text_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/text_form.cc "${text_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/text-form")
        set(range_form "${CMAKE_CURRENT_BINARY_DIR}/range-form/range_form.h")
        add_custom_command(OUTPUT "${range_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/range-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/range_form.lbxh"
                --profile ladybyte -o "${range_form}"
            DEPENDS tests/range_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/range_form.cc "${range_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/range-form")
        set(basic_form "${CMAKE_CURRENT_BINARY_DIR}/basic-form/basic_form.h")
        add_custom_command(OUTPUT "${basic_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/basic-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/basic_form.lbxh"
                --profile ladybyte -o "${basic_form}"
            DEPENDS tests/basic_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/basic_form.cc "${basic_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/basic-form")
        set(image_form "${CMAKE_CURRENT_BINARY_DIR}/image-form/image_form.h")
        add_custom_command(OUTPUT "${image_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/image-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/image_form.lbxh"
                --profile ladybyte -o "${image_form}"
            DEPENDS tests/image_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/image_form.cc "${image_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/image-form")
        set(toggle_form "${CMAKE_CURRENT_BINARY_DIR}/toggle-form/toggle_form.h")
        add_custom_command(OUTPUT "${toggle_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/toggle-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/toggle_form.lbxh"
                --profile ladybyte -o "${toggle_form}"
            DEPENDS tests/toggle_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/toggle_form.cc "${toggle_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/toggle-form")
        set(selection_form "${CMAKE_CURRENT_BINARY_DIR}/selection-form/selection_form.h")
        add_custom_command(OUTPUT "${selection_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/selection-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/selection_form.lbxh"
                --profile ladybyte -o "${selection_form}"
            DEPENDS tests/selection_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/selection_form.cc "${selection_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/selection-form")
        set(scoped_form "${CMAKE_CURRENT_BINARY_DIR}/scoped-form/scoped_form.h")
        add_custom_command(OUTPUT "${scoped_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/scoped-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/scoped_form.lbxh"
                --profile ladybyte -o "${scoped_form}"
            DEPENDS tests/scoped_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/scoped_form.cc "${scoped_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/scoped-form")
        set(semantic_list_form "${CMAKE_CURRENT_BINARY_DIR}/semantic-list-form/semantic_list_form.h")
        add_custom_command(OUTPUT "${semantic_list_form}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/semantic-list-form"
            COMMAND "${LADYBYTE_TEST_LBXC}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/semantic_list_form.lbxh"
                --profile ladybyte -o "${semantic_list_form}"
            DEPENDS tests/semantic_list_form.lbxh "${LADYBYTE_TEST_LBXC}" VERBATIM)
        target_sources(ladybyte-ui-tests PRIVATE tests/semantic_list.cc "${semantic_list_form}")
        target_include_directories(ladybyte-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/semantic-list-form")
    endif()
    catch_discover_tests(ladybyte-ui-tests TEST_PREFIX "ui.")
endif()
