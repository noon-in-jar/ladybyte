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
add_executable(ladybyte-tests smoke.cpp memory.cpp)
target_link_libraries(ladybyte-tests PRIVATE ladybyte Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-tests)

if(TARGET ladybyte-app)
    target_sources(ladybyte-tests PRIVATE window.cpp)
endif()

if(LADYBYTE_SANITIZERS OR LADYBYTE_MEMORY_VALGRIND)
    target_compile_definitions(ladybyte-tests PRIVATE LB_INSTRUMENTED)
endif()
if(LADYBYTE_SANITIZERS MATCHES "(^|,)address(,|$)")
    add_executable(memory-error memory_error.cpp)
    target_link_libraries(memory-error PRIVATE ladybyte-core)
    foreach(mode reset overflow released)
        set(expected use-after-poison)
        if(LADYBYTE_MEMORY_SYSTEM_BACKED)
            set(expected heap-use-after-free)
            if(mode STREQUAL overflow)
                set(expected heap-buffer-overflow)
            endif()
        endif()
        add_test(NAME asan-${mode} COMMAND "${CMAKE_COMMAND}"
            "-Dprogram=$<TARGET_FILE:memory-error>" "-Dmode=${mode}"
            "-Dexpected=${expected}" -P "${CMAKE_CURRENT_SOURCE_DIR}/memory_error.cmake")
    endforeach()
endif()

target_sources(ladybyte-tests PRIVATE logging.cpp)
add_executable(logging-consumer logging-consumer/main.cpp)
target_link_libraries(logging-consumer PRIVATE ladybyte::core)
add_test(NAME logging-consumer COMMAND logging-consumer)
set_tests_properties(logging-consumer PROPERTIES PASS_REGULAR_EXPRESSION "Hello 42")
target_sources(ladybyte-tests PRIVATE events.cpp)
