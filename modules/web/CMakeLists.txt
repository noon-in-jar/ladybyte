# Only load the host helper functions. Importing the native LBX package
# would apply its architecture check to the wasm32 target.
if(NOT LBX_HOST_COMPILER AND NOT "$ENV{LBX_HOST_COMPILER}" STREQUAL "")
    set(LBX_HOST_COMPILER "$ENV{LBX_HOST_COMPILER}" CACHE FILEPATH "Native lbxc" FORCE)
endif()
find_program(LBX_HOST_COMPILER NAMES lbxc HINTS "${Ladybyte_HOST_BIN}" NO_CMAKE_FIND_ROOT_PATH)
if(NOT LBX_HOST_COMPILER)
    message(FATAL_ERROR
        "Web requires native LBX 0.1.x. Set CMAKE_PREFIX_PATH to its install prefix "
        "or LBX_HOST_COMPILER to the host lbxc executable. Build LBX without Emscripten.")
endif()
get_filename_component(host_bin "${LBX_HOST_COMPILER}" DIRECTORY)
set(lbx_hints)
if(LADYBYTE_LBX_SOURCE_DIR)
    list(APPEND lbx_hints "${LADYBYTE_LBX_SOURCE_DIR}/cmake")
elseif(NOT "$ENV{LADYBYTE_LBX_SOURCE_DIR}" STREQUAL "")
    list(APPEND lbx_hints "$ENV{LADYBYTE_LBX_SOURCE_DIR}/cmake")
endif()
if(Ladybyte_HOST_BIN)
    list(APPEND lbx_hints "${CMAKE_CURRENT_SOURCE_DIR}/../../../LBX")
else()
    list(APPEND lbx_hints "${CMAKE_CURRENT_SOURCE_DIR}/../../../lbx/cmake")
endif()
find_file(lbx_helper LBXFunctions.cmake
    HINTS ${lbx_hints} "${host_bin}/.."
    PATH_SUFFIXES lib/cmake/LBX lib64/cmake/LBX
    NO_CMAKE_FIND_ROOT_PATH NO_CACHE)
if(NOT lbx_helper)
    message(FATAL_ERROR
        "Found ${LBX_HOST_COMPILER}, but LBXFunctions.cmake is missing. "
        "Install LBX with cmake --install or set LADYBYTE_LBX_SOURCE_DIR to its checkout.")
endif()
include("${lbx_helper}")
execute_process(COMMAND "${LBX_HOST_COMPILER}" --version RESULT_VARIABLE status OUTPUT_VARIABLE version)
if(NOT status EQUAL 0 OR NOT version MATCHES "^lbxc 0[.]1[.]")
    message(FATAL_ERROR "Set LBX_HOST_COMPILER to a runnable native lbxc 0.1.x")
endif()

add_library(ladybyte-web STATIC runtime.cc ../ui/portable/imperative.cc ../ui/portable/declarative.cc)
add_library(ladybyte::web ALIAS ladybyte-web)
# The portable UI consumer target resolves to the selected backend.
add_library(ladybyte::ui ALIAS ladybyte-web)
# Build the existing portable Core event implementation for wasm32; never
# import a host library. Core's GLM dependency is header-only and already
# belongs to Ladybyte. Do not enable Core's independent test targets here.
if(NOT TARGET ladybyte::core)
    function(_ladybyte_web_core)
        set(BUILD_TESTING OFF)
        set(BUILD_SHARED_LIBS OFF)
        add_subdirectory(../core "${CMAKE_CURRENT_BINARY_DIR}/core")
        target_compile_options(ladybyte-core PRIVATE -fwasm-exceptions)
    endfunction()
    _ladybyte_web_core()
endif()
# Web and UIKit share the portable imperative widgets, descriptors and reconciliation.
target_include_directories(ladybyte-web PUBLIC "../ui/include")
function(ladybyte_web_storage)
    set(BUILD_TESTING OFF)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory(../storage "${CMAKE_CURRENT_BINARY_DIR}/storage")
endfunction()
ladybyte_web_storage()
target_link_libraries(ladybyte-web PUBLIC ladybyte::core ladybyte::storage)
include("../ui/portable/PortableDrawing.cmake")
ladybyte_portable_drawing(ladybyte-web)
target_compile_features(ladybyte-web PUBLIC cxx_std_23)
target_compile_definitions(ladybyte-web PUBLIC LB_UI_WEB)
target_compile_options(ladybyte-web PUBLIC -fwasm-exceptions)
# Typed LBX builder descriptions are ordinary C++ values. Even moderate
# nested views can exceed Emscripten's 64 KiB fixed stack before the first
# frame. Reserve a configurable stack; heap growth cannot repair a stack overflow.
set(LADYBYTE_WEB_STACK_SIZE 1048576 CACHE STRING "WebAssembly stack size in bytes")
if(NOT LADYBYTE_WEB_STACK_SIZE MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "LADYBYTE_WEB_STACK_SIZE must be a positive byte count")
endif()
target_link_options(ladybyte-web PUBLIC -fwasm-exceptions -sALLOW_MEMORY_GROWTH=1
    "-sSTACK_SIZE=${LADYBYTE_WEB_STACK_SIZE}" "$<$<CONFIG:Debug>:-sSTACK_OVERFLOW_CHECK=2>"
    -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=Ladybyte -sDYNAMIC_EXECUTION=0
    # SQLite's memory-only database still needs Emscripten's transient POSIX
    # filesystem and randomness stubs. User persistence is IndexedDB, not MEMFS.
    -sEXIT_RUNTIME=0 -sFILESYSTEM=1)

function(ladybyte_web_project target)
    if(NOT kind STREQUAL "application" OR localized)
        message(FATAL_ERROR "Web requires an application with portable sources and native localization disabled")
    endif()
    set(web "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(site "${CMAKE_CURRENT_BINARY_DIR}/site")

    target_link_libraries(${target} PRIVATE ladybyte::web)
    set_property(TARGET ${target} PROPERTY CXX_EXTENSIONS OFF)
    # Copy from the linker staging directory so Windows deployment files
    # inherit site permissions even when emcc moves a private temp file.
    set(stage "${CMAKE_CURRENT_BINARY_DIR}/wasm")
    set_target_properties(${target} PROPERTIES OUTPUT_NAME app SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY "${stage}")
    add_custom_command(TARGET ${target} POST_BUILD
        BYPRODUCTS "${stage}/app.wasm" "${site}/app.js" "${site}/app.wasm"
        COMMAND "${CMAKE_COMMAND}" -E copy "${stage}/app.js" "${stage}/app.wasm" "${site}"
        VERBATIM)
    string(JSON assets GET "${json}" resources)
    string(JSON icons_json ERROR_VARIABLE icons_error GET "${json}" icons)
    if(icons_error OR icons_json STREQUAL "null")
        set(icons_json "{}")
    else()
        string(JSON icon_source GET "${icons_json}" image)
    endif()
    file(TO_CMAKE_PATH "${assets}" assets)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS "${assets}/*")
    # A removed resource disappears from DEPENDS. Track the list itself too.
    file(CONFIGURE OUTPUT "${target}-assets.txt" CONTENT "@files@" @ONLY)
    add_custom_command(OUTPUT "${site}/resources.json" "${site}/index.html" "${site}/dom.js" "${site}/storage.js"
        COMMAND "${Python3_EXECUTABLE}" "${web}/bundle.py" --splash-json "${splash}" --icons-json "${icons_json}" "${config}" "${assets}" "${site}" ${styles}
        DEPENDS ${splash_dependencies} "${icon_source}" "${config}" "${path}" "${CMAKE_CURRENT_BINARY_DIR}/${target}-assets.txt" ${files} "${web}/bundle.py" "${web}/index.html" "${web}/dom.js" "${web}/storage.js"
        VERBATIM)
    add_custom_target(${target}-site DEPENDS "${site}/resources.json" "${site}/index.html" "${site}/dom.js" "${site}/storage.js")
    add_dependencies(${target} ${target}-site)
endfunction()
