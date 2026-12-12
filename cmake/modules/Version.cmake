find_package(Git QUIET)

function(ladybyte_git output)
    execute_process(COMMAND "${GIT_EXECUTABLE}" ${ARGN}
        WORKING_DIRECTORY "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../.."
        OUTPUT_VARIABLE value OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET RESULT_VARIABLE result)
    if(result EQUAL 0)
        set(${output} "${value}" PARENT_SCOPE)
    else()
        set(${output} "" PARENT_SCOPE)
    endif()
endfunction()

set(LADYBYTE_VERSION "0.0.0")
if(Git_FOUND AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../.git")
    ladybyte_git(tag describe --tags --abbrev=0 --match "[0-9]*.[0-9]*.[0-9]*")
    if(tag)
        set(LADYBYTE_VERSION "${tag}")
    endif()
    ladybyte_git(head rev-parse --short HEAD)
    ladybyte_git(release rev-parse --short --verify "refs/tags/${tag}^{commit}")
    if(NOT tag OR NOT head STREQUAL release)
        ladybyte_git(branch symbolic-ref --quiet --short HEAD)
        if(branch)
            string(APPEND LADYBYTE_VERSION "-${branch}")
        elseif(head)
            string(APPEND LADYBYTE_VERSION "-${head}")
        endif()
    endif()
    ladybyte_git(changes status --porcelain --untracked-files=no)
    if(changes)
        string(APPEND LADYBYTE_VERSION "+dirty")
    endif()
endif()

file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/version.txt"
    CONTENT "@LADYBYTE_VERSION@\n" @ONLY)

# Git branch names may contain double quotes.
string(REPLACE "\"" "\\\"" escaped_version "${LADYBYTE_VERSION}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/ladybyte_version.h"
    CONTENT "#define LADYBYTE_BUILD_VERSION \"@escaped_version@\"\n" @ONLY)
