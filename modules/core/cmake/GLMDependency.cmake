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
