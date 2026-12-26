if(NOT CMAKE_HOST_WIN32 OR NOT CMAKE_BUILD_TYPE MATCHES "^(Release|Debug)$")
    message(FATAL_ERROR "Use the windows-universal-release or windows-universal-debug preset on Windows.")
endif()

# Each child needs its own compiler environment, cache and dependency stack.
string(TOLOWER "${CMAKE_BUILD_TYPE}" config)
set(LADYBYTE_WINDOWS_DEPS_ROOT_X86 "" CACHE PATH "Prebuilt x86 Windows dependencies")
set(LADYBYTE_WINDOWS_DEPS_ROOT_X64 "" CACHE PATH "Prebuilt x64 Windows dependencies")
set(LADYBYTE_GVSBUILD_MSYS_DIR "" CACHE PATH "MSYS2 host tools for both architectures")
if(LADYBYTE_WINDOWS_DEPS_ROOT OR LADYBYTE_PANGO_ROOT)
    message(FATAL_ERROR "Use LADYBYTE_WINDOWS_DEPS_ROOT_X86 and LADYBYTE_WINDOWS_DEPS_ROOT_X64 for the universal SDK.")
endif()
add_custom_target(windows-sdk ALL
    COMMAND "${CMAKE_COMMAND}" -E env
        "LB_UNIVERSAL_BUILD=${CMAKE_CURRENT_BINARY_DIR}"
        "LB_SDK_X86=${LADYBYTE_WINDOWS_DEPS_ROOT_X86}"
        "LB_SDK_X64=${LADYBYTE_WINDOWS_DEPS_ROOT_X64}"
        "LB_SDK_MSYS=${LADYBYTE_GVSBUILD_MSYS_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-windows.cmd" "${config}"
    USES_TERMINAL VERBATIM)

set(sdk "lib/cmake/Ladybyte")
configure_file(cmake/InstallUniversal.cmake.in InstallUniversal.cmake @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/InstallUniversal.cmake")
install(FILES cmake/WindowsDependencies.cmake
    "${CMAKE_CURRENT_BINARY_DIR}/x64/LadybyteConfigVersion.cmake"
    DESTINATION "${sdk}")
install(FILES cmake/UniversalConfig.cmake DESTINATION "${sdk}" RENAME LadybyteConfig.cmake)
install(FILES tools/ladybyte-universal.cmd DESTINATION bin RENAME ladybyte.cmd)
