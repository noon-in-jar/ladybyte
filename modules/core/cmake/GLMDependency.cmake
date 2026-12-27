# The mobile/Web source SDK contains the same architecture-independent
# headers selected at the host SDK build. Never import a host GLM binary
# when cross-compiling the installed source tree.
if(NOT TARGET glm::glm AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/../include/glm/glm.hpp")
    add_library(ladybyte-sdk-glm INTERFACE)
    target_include_directories(ladybyte-sdk-glm SYSTEM INTERFACE "${CMAKE_CURRENT_LIST_DIR}/../include")
    add_library(glm::glm ALIAS ladybyte-sdk-glm)
    add_library(glm::glm-header-only ALIAS ladybyte-sdk-glm)
endif()

if(NOT TARGET glm::glm)
    find_package(glm 1.0.3 CONFIG QUIET)
endif()

if(NOT TARGET glm::glm)
    include(FetchContent)
    set(GLM_BUILD_LIBRARY OFF CACHE BOOL "Build GLM as a compiled library")
    FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 1.0.3
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(glm)
endif()

# Resolve the actual public header root for the selected package, including
# external package-manager installs (where glm_SOURCE_DIR is unset).
function(ladybyte_glm_header_root result)
    set(candidates)
    foreach(target glm::glm-header-only glm::glm)
        if(TARGET "${target}")
            get_target_property(dirs "${target}" INTERFACE_INCLUDE_DIRECTORIES)
            foreach(dir IN LISTS dirs)
                if(dir MATCHES "^\\$<BUILD_INTERFACE:(.*)>$")
                    set(dir "${CMAKE_MATCH_1}")
                endif()
                list(APPEND candidates "${dir}")
            endforeach()
        endif()
    endforeach()
    if(glm_SOURCE_DIR)
        list(APPEND candidates "${glm_SOURCE_DIR}")
    endif()
    foreach(candidate IN LISTS candidates)
        if(IS_ABSOLUTE "${candidate}" AND EXISTS "${candidate}/glm/glm.hpp"
           AND EXISTS "${candidate}/glm/gtc/quaternion.hpp")
            set(${result} "${candidate}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "Could not resolve GLM headers from the selected GLM package")
endfunction()
