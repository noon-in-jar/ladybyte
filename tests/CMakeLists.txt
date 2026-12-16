find_package(Catch2 3 CONFIG QUIET)
if(NOT Catch2_FOUND)
    include(FetchContent)
    file(STRINGS "${PROJECT_SOURCE_DIR}/cmake/dependencies/Catch2.version" catch2_tag LIMIT_COUNT 1)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG "${catch2_tag}"
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
endif()

include(Catch)
add_executable(ladybyte-tests integration/core/test_smoke.cpp unit/core/memory/test_memory.cpp)
target_link_libraries(ladybyte-tests PRIVATE ladybyte Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-tests)

if(TARGET ladybyte-platform)
    add_executable(ladybyte-platform-tests window.cpp
        integration/platform/test_events.cpp integration/platform/test_event_waiter.cpp
        integration/platform/test_capabilities.cpp integration/platform/test_event_loop.cpp
        integration/platform/test_identities.cpp)
    target_include_directories(ladybyte-platform-tests PRIVATE ../modules/platform/src/private)
    target_link_libraries(ladybyte-platform-tests PRIVATE ladybyte::platform Catch2::Catch2WithMain)
    if(NOT LADYBYTE_WINDOWING)
        target_compile_definitions(ladybyte-platform-tests PRIVATE LADYBYTE_TEST_HEADLESS)
    elseif(APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        enable_language(OBJCXX)
        target_sources(ladybyte-platform-tests PRIVATE integration/platform/test_display_observer.mm)
        set_property(TARGET ladybyte-platform-tests PROPERTY OBJCXX_STANDARD 23)
        set_source_files_properties(integration/platform/test_display_observer.mm
            PROPERTIES COMPILE_DEFINITIONS LADYBYTE_MACOS COMPILE_OPTIONS "-fobjc-arc")
    endif()
    catch_discover_tests(ladybyte-platform-tests)
    add_executable(platform-consumer consumer/platform.cpp)
    target_link_libraries(platform-consumer PRIVATE ladybyte::platform)
    add_test(NAME platform-consumer COMMAND platform-consumer)

    add_executable(platform-context-lifetime integration/platform/test_context_lifetime.cpp)
    set(context_lifetime_modes closed-window waiter uninitialized-context wrong-thread)
    if(TARGET ladybyte-app)
        target_link_libraries(platform-context-lifetime PRIVATE ladybyte::app)
        list(APPEND context_lifetime_modes stopped-app)
    else()
        target_link_libraries(platform-context-lifetime PRIVATE ladybyte::platform)
    endif()
    foreach(mode IN LISTS context_lifetime_modes)
        set(expected "Platform context destroyed with live borrowers")
        if(mode STREQUAL "wrong-thread")
            set(expected "Platform context destroyed off its main thread")
        endif()
        add_test(NAME platform-context-${mode} COMMAND "${CMAKE_COMMAND}"
            "-Dprogram=$<TARGET_FILE:platform-context-lifetime>" "-Dmode=${mode}"
            "-Dexpected=${expected}" "-P${CMAKE_CURRENT_SOURCE_DIR}/integration/core/AssertionFailure.cmake")
    endforeach()
    add_test(NAME platform-context-recreate COMMAND platform-context-lifetime recreate)
endif()
if(TARGET ladybyte-app)
    target_sources(ladybyte-tests PRIVATE integration/app/test_application.cpp integration/app/test_dispatcher.cpp)
    add_executable(app-consumer consumer/app.cpp)
    target_link_libraries(app-consumer PRIVATE ladybyte::app)
    add_test(NAME app-consumer COMMAND app-consumer)
endif()

if(LADYBYTE_SANITIZERS OR LADYBYTE_MEMORY_VALGRIND)
    target_compile_definitions(ladybyte-tests PRIVATE LB_INSTRUMENTED)
endif()
if(LADYBYTE_SANITIZERS MATCHES "(^|,)address(,|$)")
    add_executable(memory-error integration/core/test_memory_error.cpp)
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
            "-Dexpected=${expected}" -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/core/MemoryError.cmake")
    endforeach()
endif()

target_sources(ladybyte-tests PRIVATE unit/core/io/logging/test_logging.cpp)
add_executable(logging-consumer consumer/core/test_logging.cpp)
target_link_libraries(logging-consumer PRIVATE ladybyte::core)
add_test(NAME logging-consumer COMMAND logging-consumer)
set_tests_properties(logging-consumer PROPERTIES PASS_REGULAR_EXPRESSION "Hello 42")
target_sources(ladybyte-tests PRIVATE unit/core/events/test_events.cpp
    unit/core/time/test_time.cpp
    unit/core/concurrency/test_concurrency.cpp)

if(TARGET ladybyte-text)
    add_executable(ladybyte-text-tests text.cpp)
    target_link_libraries(ladybyte-text-tests PRIVATE ladybyte::text Catch2::Catch2WithMain)
    target_compile_definitions(ladybyte-text-tests PRIVATE LB_FONTS="${CMAKE_CURRENT_SOURCE_DIR}/fonts/")
    target_compile_options(ladybyte-text-tests PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    catch_discover_tests(ladybyte-text-tests)
endif()
if(TARGET ladybyte-canvas)
    add_executable(ladybyte-canvas-tests unit/canvas/test_canvas.cpp)
    target_link_libraries(ladybyte-canvas-tests PRIVATE ladybyte::canvas Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-canvas-tests)
endif()
if(TARGET ladybyte-ui)
    target_sources(ladybyte-tests PRIVATE ui.cpp)
    target_compile_options(ladybyte-tests PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_compile_definitions(ladybyte-tests PRIVATE LB_FONTS="${CMAKE_CURRENT_SOURCE_DIR}/fonts/")
endif()

if(TARGET hello-ui)
    add_test(NAME hello-ui-headless COMMAND hello-ui --smoke headless)
    set_tests_properties(hello-ui-headless PROPERTIES TIMEOUT 20)
endif()

add_executable(ladybyte-allocation-failure integration/core/test_allocation_failure.cpp)
target_link_libraries(ladybyte-allocation-failure PRIVATE ladybyte::core)
foreach(mode uninitialized shutdown invalid-output)
    add_test(NAME allocation-failure-${mode} COMMAND "${CMAKE_COMMAND}"
        "-Dprogram=$<TARGET_FILE:ladybyte-allocation-failure>" "-Dmode=${mode}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/core/AllocationFailure.cmake")
endforeach()

target_sources(ladybyte-tests PRIVATE unit/core/diagnostics/test_diagnostics.cpp
    unit/core/utility/test_utility.cpp)
target_compile_definitions(ladybyte-tests PRIVATE LADYBYTE_TEST_SANITIZERS="${LADYBYTE_SANITIZERS}")
foreach(assert_config debug release)
    add_executable(ladybyte-assert-${assert_config} integration/core/test_assert.cpp)
    target_link_libraries(ladybyte-assert-${assert_config} PRIVATE ladybyte::core)
    target_compile_definitions(ladybyte-assert-${assert_config} PRIVATE
        LADYBYTE_TEST_ASSERT_DEBUG=$<STREQUAL:${assert_config},debug>)
    add_test(NAME assertion-evaluation-${assert_config} COMMAND ladybyte-assert-${assert_config} evaluation)
    add_test(NAME verification-failure-${assert_config} COMMAND "${CMAKE_COMMAND}"
        "-Dprogram=$<TARGET_FILE:ladybyte-assert-${assert_config}>" "-Dmode=verify"
        "-Dexpected=false[|]verification message" -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/core/AssertionFailure.cmake")
endforeach()
add_test(NAME assertion-disabled-release COMMAND ladybyte-assert-release assert)
foreach(mode assert panic default)
    if(mode STREQUAL "assert")
        set(expected "false[|]assertion message")
    elseif(mode STREQUAL "panic")
        set(expected "[|]panic message")
    else()
        set(expected "Ladybyte panic: default panic")
    endif()
    add_test(NAME fatal-${mode} COMMAND "${CMAKE_COMMAND}"
        "-Dprogram=$<TARGET_FILE:ladybyte-assert-debug>" "-Dmode=${mode}"
        "-Dexpected=${expected}" -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/core/AssertionFailure.cmake")
endforeach()

if(TARGET ladybyte-math)
    add_executable(ladybyte-math-tests unit/math/test_math.cpp)
    target_link_libraries(ladybyte-math-tests PRIVATE ladybyte::math Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-math-tests)
endif()

if(TARGET ladybyte-image)
    add_subdirectory("${PROJECT_SOURCE_DIR}/modules/image/tests" image)
endif()

if(TARGET ladybyte-graphics)
    add_executable(ladybyte-graphics-tests unit/graphics/test_graphics.cpp)
    target_link_libraries(ladybyte-graphics-tests PRIVATE
        ladybyte::graphics ladybyte-sanitizers Catch2::Catch2WithMain)
    if(TARGET ladybyte-math)
        target_link_libraries(ladybyte-graphics-tests PRIVATE ladybyte::math)
    endif()
    catch_discover_tests(ladybyte-graphics-tests)
endif()

if(NOT CMAKE_CROSSCOMPILING)
    include(GNUInstallDirs)
    foreach(component IN ITEMS math graphics)
        if(NOT TARGET ladybyte-${component})
            continue()
        endif()
        add_test(NAME ${component}-installed-consumer
            COMMAND "${CMAKE_COMMAND}"
                "-Droot_build=${PROJECT_BINARY_DIR}"
                "-Dconsumer_source=${CMAKE_CURRENT_SOURCE_DIR}/consumer/${component}"
                "-Dconsumer_work=${CMAKE_CURRENT_BINARY_DIR}/${component}-consumer/$<CONFIG>"
                "-Dpackage_path=${CMAKE_INSTALL_LIBDIR}/cmake/ladybyte"
                "-Dinstall_bindir=${CMAKE_INSTALL_BINDIR}"
                "-Dgenerator=${CMAKE_GENERATOR}"
                "-Dgenerator_platform=${CMAKE_GENERATOR_PLATFORM}"
                "-Dgenerator_toolset=${CMAKE_GENERATOR_TOOLSET}"
                "-Dosx_architectures=${CMAKE_OSX_ARCHITECTURES}"
                "-Dcompiler=${CMAKE_CXX_COMPILER}"
                "-Dconfig=$<CONFIG>"
                "-Dsanitizers=${LADYBYTE_SANITIZERS}"
                "-Dctest=${CMAKE_CTEST_COMMAND}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/consumer/run_installed.cmake")
    endforeach()
endif()
