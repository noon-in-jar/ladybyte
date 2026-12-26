cmake_minimum_required(VERSION 4.0)
project(Counter LANGUAGES C CXX)
set(LADYBYTE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Ladybyte source")
set(LADYBYTE_BUILD_LBX ON CACHE BOOL "")
add_subdirectory("${LADYBYTE_SOURCE_DIR}" ladybyte EXCLUDE_FROM_ALL)
add_executable(Counter)
ladybyte_configure_project(TARGET Counter MANIFEST ladybyte.toml)

if(LADYBYTE_WEB)
    include(CTest)
    if(BUILD_TESTING)
        find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
        set(tests "${LADYBYTE_SOURCE_DIR}/modules/web/tests")
        # Exercise the identical renderer-neutral contract with the wasm32 toolchain.
        add_executable(ladybyte-web-contract-test "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/contract.cc")
        target_include_directories(ladybyte-web-contract-test PRIVATE "${LADYBYTE_SOURCE_DIR}/modules/ui/include")
        target_link_libraries(ladybyte-web-contract-test PRIVATE ladybyte::core)
        target_compile_options(ladybyte-web-contract-test PRIVATE -fwasm-exceptions)
        target_link_options(ladybyte-web-contract-test PRIVATE -fwasm-exceptions)
        add_test(NAME web.contract COMMAND ladybyte-web-contract-test)
        add_test(NAME web.bundle COMMAND "${Python3_EXECUTABLE}" -B "${tests}/test_bundle.py")
        set(LADYBYTE_TEST_BROWSER "" CACHE FILEPATH "Chromium executable for DOM tests")
        if(LADYBYTE_TEST_BROWSER)
            find_program(NODE_FOR_TESTS node NO_CMAKE_FIND_ROOT_PATH REQUIRED)
            add_test(NAME web.browser COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${CMAKE_CURRENT_BINARY_DIR}/site")
            # Use the same imperative view fixture as the native UI suite.
            set(imperative_site "${CMAKE_CURRENT_BINARY_DIR}/imperative-site")
            file(MAKE_DIRECTORY "${imperative_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${imperative_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${imperative_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${imperative_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            add_executable(ladybyte-web-imperative-test "${tests}/imperative_main.cc")
            target_link_libraries(ladybyte-web-imperative-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-imperative-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${imperative_site}")
            add_test(NAME web.imperative COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${imperative_site}" imperative)
            set(text_site "${CMAKE_CURRENT_BINARY_DIR}/text-site")
            file(MAKE_DIRECTORY "${text_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${text_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${text_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${text_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            set(text_form "${CMAKE_CURRENT_BINARY_DIR}/text-form/text_form.h")
            add_custom_command(OUTPUT "${text_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/text-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/text_form.lbxh"
                    --profile ladybyte -o "${text_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/text_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-text-test "${tests}/text_main.cc" "${text_form}")
            target_include_directories(ladybyte-web-text-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/text-form")
            target_link_libraries(ladybyte-web-text-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-text-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${text_site}")
            add_test(NAME web.text COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${text_site}" text)
            set(range_site "${CMAKE_CURRENT_BINARY_DIR}/range-site")
            file(MAKE_DIRECTORY "${range_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${range_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${range_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${range_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            set(range_form "${CMAKE_CURRENT_BINARY_DIR}/range-form/range_form.h")
            add_custom_command(OUTPUT "${range_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/range-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/range_form.lbxh"
                    --profile ladybyte -o "${range_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/range_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-range-test "${tests}/range_main.cc" "${range_form}")
            target_include_directories(ladybyte-web-range-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/range-form")
            target_link_libraries(ladybyte-web-range-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-range-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${range_site}")
            add_test(NAME web.range COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${range_site}" range)
            set(basic_site "${CMAKE_CURRENT_BINARY_DIR}/basic-site")
            file(MAKE_DIRECTORY "${basic_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${basic_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${basic_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${basic_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            set(basic_form "${CMAKE_CURRENT_BINARY_DIR}/basic-form/basic_form.h")
            add_custom_command(OUTPUT "${basic_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/basic-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/basic_form.lbxh"
                    --profile ladybyte -o "${basic_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/basic_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-basic-test "${tests}/basic_main.cc" "${basic_form}")
            target_include_directories(ladybyte-web-basic-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/basic-form")
            target_link_libraries(ladybyte-web-basic-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-basic-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${basic_site}")
            add_test(NAME web.basic COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${basic_site}" basic)
            set(image_site "${CMAKE_CURRENT_BINARY_DIR}/image-site")
            add_custom_command(OUTPUT "${image_site}/resources.json" "${image_site}/index.html" "${image_site}/dom.js"
                COMMAND "${Python3_EXECUTABLE}" -B "${tests}/image_assets.py" "${image_site}"
                DEPENDS "${tests}/image_assets.py" "${LADYBYTE_SOURCE_DIR}/modules/web/bundle.py"
                    "${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${LADYBYTE_SOURCE_DIR}/modules/web/dom.js"
                    "${LADYBYTE_SOURCE_DIR}/tools/ladybyte" VERBATIM)
            add_custom_target(ladybyte-web-image-site DEPENDS "${image_site}/resources.json" "${image_site}/index.html" "${image_site}/dom.js")
            set(image_form "${CMAKE_CURRENT_BINARY_DIR}/image-form/image_form.h")
            add_custom_command(OUTPUT "${image_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/image-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/image_form.lbxh"
                    --profile ladybyte -o "${image_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/image_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-image-test "${tests}/image_main.cc" "${image_form}")
            add_dependencies(ladybyte-web-image-test ladybyte-web-image-site)
            target_include_directories(ladybyte-web-image-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/image-form")
            target_link_libraries(ladybyte-web-image-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-image-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${image_site}")
            add_test(NAME web.image COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${image_site}" image)
            set(toggle_site "${CMAKE_CURRENT_BINARY_DIR}/toggle-site")
            file(MAKE_DIRECTORY "${toggle_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${toggle_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${toggle_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${toggle_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            set(toggle_form "${CMAKE_CURRENT_BINARY_DIR}/toggle-form/toggle_form.h")
            add_custom_command(OUTPUT "${toggle_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/toggle-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/toggle_form.lbxh"
                    --profile ladybyte -o "${toggle_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/toggle_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-toggle-test "${tests}/toggle_main.cc" "${toggle_form}")
            target_include_directories(ladybyte-web-toggle-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/toggle-form")
            target_link_libraries(ladybyte-web-toggle-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-toggle-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${toggle_site}")
            add_test(NAME web.toggle COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${toggle_site}" toggle)
            set(selection_site "${CMAKE_CURRENT_BINARY_DIR}/selection-site")
            file(MAKE_DIRECTORY "${selection_site}")
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/index.html" "${selection_site}/index.html" COPYONLY)
            configure_file("${LADYBYTE_SOURCE_DIR}/modules/web/dom.js" "${selection_site}/dom.js" COPYONLY)
            file(GENERATE OUTPUT "${selection_site}/resources.json" CONTENT "{\"global\":[],\"css\":{},\"scoped\":{},\"images\":{}}")
            set(selection_form "${CMAKE_CURRENT_BINARY_DIR}/selection-form/selection_form.h")
            add_custom_command(OUTPUT "${selection_form}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/selection-form"
                COMMAND "${LBX_HOST_COMPILER}" "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/selection_form.lbxh"
                    --profile ladybyte -o "${selection_form}"
                DEPENDS "${LADYBYTE_SOURCE_DIR}/modules/ui/tests/selection_form.lbxh" "${LBX_HOST_COMPILER}" VERBATIM)
            add_executable(ladybyte-web-selection-test "${tests}/selection_main.cc" "${selection_form}")
            target_include_directories(ladybyte-web-selection-test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/selection-form")
            target_link_libraries(ladybyte-web-selection-test PRIVATE ladybyte::ui)
            set_target_properties(ladybyte-web-selection-test PROPERTIES
                OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${selection_site}")
            add_test(NAME web.selection COMMAND "${NODE_FOR_TESTS}" "${tests}/browser.mjs"
                "${LADYBYTE_TEST_BROWSER}" "${selection_site}" selection)
        endif()
    endif()
endif()
