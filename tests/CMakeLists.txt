find_package(Catch2 3 CONFIG QUIET)
if(NOT Catch2_FOUND)
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.1
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
endif()

include(Catch)
add_executable(ladybyte-tests smoke.cpp)
target_link_libraries(ladybyte-tests PRIVATE ladybyte Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-tests)

if(TARGET ladybyte-app)
    target_sources(ladybyte-tests PRIVATE window.cpp)
endif()
