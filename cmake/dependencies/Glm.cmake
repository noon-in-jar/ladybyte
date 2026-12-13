find_package(glm 1.0.3 EXACT CONFIG QUIET)
if(NOT TARGET glm::glm-header-only)
    include(FetchContent)
    FetchContent_Declare(glm
        URL https://codeload.github.com/g-truc/glm/tar.gz/refs/tags/1.0.3
        URL_HASH SHA256=6775e47231a446fd086d660ecc18bcd076531cfedd912fbd66e576b118607001
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
    set(GLM_BUILD_LIBRARY OFF)
    set(GLM_BUILD_TESTS OFF)
    set(GLM_BUILD_INSTALL OFF)
    FetchContent_MakeAvailable(glm)
endif()
