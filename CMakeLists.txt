cmake_minimum_required(VERSION 4.0)

if(LADYBYTE_WINDOWS_UNIVERSAL)
    project(LadybyteUniversal LANGUAGES NONE)
    include(cmake/WindowsUniversal.cmake)
    return()
endif()

project(Ladybyte VERSION 0.1.0 LANGUAGES C CXX)
include(GNUInstallDirs)

option(LADYBYTE_WEB "Build the DOM backend with Emscripten" OFF)
if(LADYBYTE_WEB)
    if(NOT EMSCRIPTEN)
        message(FATAL_ERROR "LADYBYTE_WEB requires the Emscripten CMake toolchain (use emcmake cmake)")
    endif()
    include(cmake/LadybyteProject.cmake)
    add_subdirectory(modules/web)
    return()
endif()

# Apple platform and localization backends use Objective-C++ sources. Enable
# the language at the framework root so its compiler rules are visible to
# targets in every module directory.
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Enable Clang Tidy ---
option(LADYBYTE_ENABLE_CLANG_TIDY "Enable clang-tidy static analysis" OFF)

if(LADYBYTE_ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)

    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}")
    set(CMAKE_OBJCXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}")
endif()

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
else()
    # Keep the consuming project's test setting outside Ladybyte's directory scope.
    set(BUILD_TESTING OFF)
endif()
if(BUILD_TESTING)
    include(cmake/Catch2Dependency.cmake)
    add_test(NAME windows.dependency.architecture COMMAND "${CMAKE_COMMAND}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests/WindowsArchitecture.cmake")
endif()

# Resolve Windows text/runtime dependencies once, before test targets are
# created. Optional localization uses the same architecture and prefix.
option(LADYBYTE_BUILD_I18N "Build ICU internationalization" OFF)
option(LADYBYTE_BUILD_L10N "Build translation support (includes i18n)" OFF)
if(WIN32 AND MSVC AND CMAKE_HOST_WIN32 AND NOT CMAKE_CROSSCOMPILING)
    include(cmake/WindowsDependencies.cmake)
    ladybyte_windows_dependency_root(LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT)
    # Catch test discovery and execution need matching DLLs without changing
    # the user's global PATH. Do not alter a parent project's launcher.
    if(PROJECT_IS_TOP_LEVEL)
        # Catch2 3.8 discovers tests as a post-link command. It does not
        # honor CMake's TEST_LAUNCHER at discovery time. Stage the matching
        # DLLs in a common runtime directory so tools and tests run directly.
        if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
            set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
        endif()
        file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
        file(GLOB ladybyte_windows_dlls "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/bin/*.dll")
        if(ladybyte_windows_dlls)
            file(COPY ${ladybyte_windows_dlls} DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
        endif()
        if(BUILD_TESTING)
            set(CMAKE_TEST_LAUNCHER "${CMAKE_COMMAND};-E;env;--modify;PATH=path_list_prepend:${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/bin;--")
        endif()
    endif()
endif()

if(ANDROID)
    include(cmake/AndroidDependencies.cmake)
    ladybyte_android_dependencies()
    if(LADYBYTE_BUILD_I18N OR LADYBYTE_BUILD_L10N OR LADYBYTE_BUILD_LBX)
        message(FATAL_ERROR "Android currently builds the native UI without localization; use the installed host LBX compiler")
    endif()
endif()

# --- Modules ---
add_subdirectory(modules/core)
add_subdirectory(modules/resources)
add_subdirectory(modules/animation)
add_subdirectory(modules/css)
# The installed native SDK requires an SDL3 package even when we fetch SDL.
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_CROSSCOMPILING)
    set(SDL_INSTALL ON)
    if(MSVC)
        # Match the per-architecture package hint in LadybyteConfig.cmake.
        set(SDL_INSTALL_CMAKEDIR_ROOT "${CMAKE_INSTALL_LIBDIR}/cmake/SDL3" CACHE STRING "SDL package directory" FORCE)
    endif()
endif()
add_subdirectory(modules/platform)
add_subdirectory(modules/storage)
add_subdirectory(modules/text)
add_subdirectory(modules/graphics)
add_subdirectory(modules/ui)
add_subdirectory(modules/application)
add_subdirectory(modules/assets)

option(LADYBYTE_BUILD_LBX "Build the optional LBX compiler" OFF)
if(LADYBYTE_BUILD_LBX)
    set(LADYBYTE_LBX_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lbx" CACHE PATH "LBX source checkout")
    if(NOT EXISTS "${LADYBYTE_LBX_SOURCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "Clone https://github.com/noon-in-jar/lbx beside Ladybyte or set LADYBYTE_LBX_SOURCE_DIR to its checkout.")
    endif()
    add_subdirectory("${LADYBYTE_LBX_SOURCE_DIR}" modules/lbx)
    if(PROJECT_IS_TOP_LEVEL)
        add_subdirectory(examples/lbx_desktop)
        add_subdirectory(examples/navigation)
    endif()
endif()

# --- Aggregate target ---
add_library(ladybyte INTERFACE)
add_library(ladybyte::ladybyte ALIAS ladybyte)

target_link_libraries(ladybyte INTERFACE
    ladybyte::core
    ladybyte::resources
    ladybyte::assets
    ladybyte::animation
    ladybyte::css
    ladybyte::platform
    ladybyte::storage
    ladybyte::graphics
    ladybyte::application
)

option(LADYBYTE_BUILD_DOCS "Enable the documentation target" OFF)
if(LADYBYTE_BUILD_DOCS)
    add_subdirectory(docs)
endif()

include(cmake/LadybyteProject.cmake)

# A separate consumer build exercises the public CMake interface and installer.
option(LADYBYTE_TEST_PROJECTS "Build and run generated projects in CTest" OFF)
if(BUILD_TESTING AND LADYBYTE_TEST_PROJECTS AND NOT CMAKE_CROSSCOMPILING)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_test(NAME project.splash_packaging COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_splash.py")
    set(project_test_args)
    if(glm_SOURCE_DIR)
        list(APPEND project_test_args --glm "${glm_SOURCE_DIR}")
    endif()
    if(LADYBYTE_TEST_FONT)
        list(APPEND project_test_args --font "${LADYBYTE_TEST_FONT}")
    endif()
    add_test(NAME project.integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_project.py" ${project_test_args})
    set_tests_properties(project.integration PROPERTIES RUN_SERIAL TRUE)
    if(LADYBYTE_BUILD_LBX)
        add_test(NAME project.ui_sources COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_ui_sources.py" "$<TARGET_FILE:lbxc>"
            "${LADYBYTE_LBX_SOURCE_DIR}/cmake/LBXFunctions.cmake")
        if(TARGET lbpack)
            add_test(NAME project.android_lbx COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_android_lbx.py" "$<TARGET_FILE:lbxc>"
                "${LADYBYTE_LBX_SOURCE_DIR}/cmake/LBXFunctions.cmake" "$<TARGET_FILE:lbpack>")
        endif()
    endif()
endif()

if(LADYBYTE_BUILD_I18N OR LADYBYTE_BUILD_L10N)
    include(cmake/ICUDependency.cmake)
    add_subdirectory(modules/i18n)
    target_link_libraries(ladybyte INTERFACE $<BUILD_INTERFACE:ladybyte::i18n>)
endif()
if(LADYBYTE_BUILD_L10N)
    add_subdirectory(modules/l10n)
    target_link_libraries(ladybyte INTERFACE $<BUILD_INTERFACE:ladybyte::l10n>)
endif()
if(LADYBYTE_BUILD_L10N AND PROJECT_IS_TOP_LEVEL)
    add_subdirectory(examples/localization)
endif()

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_CROSSCOMPILING)
    include(cmake/InstallSDK.cmake)
endif()
