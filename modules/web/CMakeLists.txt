set(LADYBYTE_LBX_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../lbx" CACHE PATH "LBX checkout")
include("${LADYBYTE_LBX_SOURCE_DIR}/cmake/LBXFunctions.cmake")
find_program(LBX_HOST_COMPILER NAMES lbxc NO_CMAKE_FIND_ROOT_PATH REQUIRED)
execute_process(COMMAND "${LBX_HOST_COMPILER}" --version RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "Set LBX_HOST_COMPILER to a runnable native lbxc")
endif()

add_library(ladybyte-web STATIC runtime.cc)
add_library(ladybyte::web ALIAS ladybyte-web)
# Expose only the portable state header from native UI.
configure_file(../ui/include/ladybyte/ui/declarative/state.h
    include/ladybyte/ui/declarative/state.h COPYONLY)
target_include_directories(ladybyte-web PUBLIC include "${CMAKE_CURRENT_BINARY_DIR}/include")
target_compile_features(ladybyte-web PUBLIC cxx_std_23)
target_compile_options(ladybyte-web PUBLIC -fwasm-exceptions)
target_link_options(ladybyte-web PUBLIC -fwasm-exceptions -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=Ladybyte -sDYNAMIC_EXECUTION=0
    -sEXIT_RUNTIME=0 -sFILESYSTEM=0)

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
    file(TO_CMAKE_PATH "${assets}" assets)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS "${assets}/*")
    # A removed resource disappears from DEPENDS. Track the list itself too.
    file(CONFIGURE OUTPUT "${target}-assets.txt" CONTENT "@files@" @ONLY)
    add_custom_command(OUTPUT "${site}/resources.json" "${site}/index.html" "${site}/dom.js"
        COMMAND "${Python3_EXECUTABLE}" "${web}/bundle.py" "${config}" "${assets}" "${site}" ${styles}
        DEPENDS "${config}" "${path}" "${CMAKE_CURRENT_BINARY_DIR}/${target}-assets.txt" ${files} "${web}/bundle.py" "${web}/index.html" "${web}/dom.js"
        VERBATIM)
    add_custom_target(${target}-site DEPENDS "${site}/resources.json" "${site}/index.html" "${site}/dom.js")
    add_dependencies(${target} ${target}-site)
endfunction()
