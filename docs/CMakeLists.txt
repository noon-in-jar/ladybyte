cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(LadybyteDocs LANGUAGES NONE)
endif()

find_program(NPM npm REQUIRED)
find_program(DOXYGEN doxygen REQUIRED)
find_program(DOT dot REQUIRED)
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)

set(awesome "${CMAKE_CURRENT_BINARY_DIR}/doxygen-awesome.css")
file(DOWNLOAD
    https://raw.githubusercontent.com/jothepro/doxygen-awesome-css/v2.4.0/doxygen-awesome.css
    "${awesome}"
    EXPECTED_HASH SHA256=6ae8743fc34cf30b57528dd9e9887c18110116fe416bbda2ca53eb218d50dc41
    TLS_VERIFY ON)
configure_file(Doxyfile.in Doxyfile @ONLY)
add_custom_target(docs
    COMMAND "${CMAKE_COMMAND}" -E rm -rf static/api
    COMMAND "${DOXYGEN}" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    COMMAND "${Python3_EXECUTABLE}" prepare.py "${CMAKE_CURRENT_BINARY_DIR}/ladybyte.tag"
    COMMAND "${NPM}" run build
    COMMAND "${Python3_EXECUTABLE}" check.py
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM USES_TERMINAL)
