include(CMakePackageConfigHelpers)
set(sdk "${CMAKE_INSTALL_LIBDIR}/cmake/Ladybyte")
set(notices "${CMAKE_INSTALL_DATADIR}/licenses/Ladybyte")
install(FILES LICENSE DESTINATION "${notices}")
install(TARGETS ladybyte EXPORT LadybyteTargets)
foreach(module core resources animation css platform storage text drawing graphics ui application assets i18n l10n)
    if(TARGET ladybyte-${module})
        set_target_properties(ladybyte-${module} PROPERTIES EXPORT_NAME "${module}")
        install(TARGETS ladybyte-${module} EXPORT LadybyteTargets
            FILE_SET HEADERS DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
            INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
        install(DIRECTORY "modules/${module}/include/" "${CMAKE_CURRENT_BINARY_DIR}/modules/${module}/include/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" OPTIONAL)
    endif()
endforeach()
# Bundle the exact Windows headers, import libraries, DLLs and notices
# used to build Ladybyte. No build-tree paths leak into the installed SDK.
if(WIN32 AND MSVC AND LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT)
    set(windows_deps "${sdk}/deps/windows")
    install(DIRECTORY "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/include"
        "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/lib" DESTINATION "${windows_deps}"
        PATTERN "*.pc" EXCLUDE PATTERN "cmake" EXCLUDE)
    install(DIRECTORY "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/bin/" DESTINATION "${windows_deps}/bin"
        FILES_MATCHING PATTERN "*.dll" PATTERN "msgfmt.exe")
    install(DIRECTORY "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/share/doc/" DESTINATION "${windows_deps}/share/doc" OPTIONAL)
    install(DIRECTORY "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/etc/fonts/" DESTINATION "${windows_deps}/etc/fonts" OPTIONAL)
    install(DIRECTORY "${LADYBYTE_WINDOWS_DEPS_RESOLVED_ROOT}/share/fontconfig/" DESTINATION "${windows_deps}/share/fontconfig" OPTIONAL)
endif()
# Header-only GLM has no install rules when populated as a subproject.
if(glm_SOURCE_DIR)
    install(DIRECTORY "${glm_SOURCE_DIR}/glm" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        PATTERN "CMakeLists.txt" EXCLUDE)
    install(FILES "${glm_SOURCE_DIR}/copying.txt" DESTINATION "${notices}/glm")
    set(bundled_glm ON)
endif()
if(TARGET lbxc)
    install(FILES "${LADYBYTE_LBX_SOURCE_DIR}/LICENSE" DESTINATION "${notices}/LBX")
endif()
install(EXPORT LadybyteTargets NAMESPACE ladybyte:: DESTINATION "${sdk}")
configure_package_config_file(cmake/LadybyteConfig.cmake.in LadybyteConfig.cmake
    INSTALL_DESTINATION "${sdk}" PATH_VARS CMAKE_INSTALL_INCLUDEDIR CMAKE_INSTALL_BINDIR)
# Emscripten consumes only source files. Check native ABI in the config
# after selecting the backend so a 64-bit host can target wasm32.
write_basic_package_version_file(LadybyteConfigVersion.cmake COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/LadybyteConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/LadybyteConfigVersion.cmake"
    cmake/LadybyteProject.cmake cmake/CopyRuntimeDlls.cmake cmake/PangoDependency.cmake
    cmake/ICUDependency.cmake cmake/FreetypeDependency.cmake cmake/WindowsDependencies.cmake cmake/LibuvDependency.cmake
    cmake/ZstdDependency.cmake modules/resources/cmake/LadybyteResources.cmake
    DESTINATION "${sdk}")
# GLM is used by public Core geometry values in every renderer. Bundle
# headers even when GLM was found as a system package rather than fetched.
# Both cross-build source trees use their own relocatable header directory.
if(NOT EXISTS "${LADYBYTE_GLM_INCLUDE_DIR}/glm/glm.hpp")
    message(FATAL_ERROR "The cross-target SDK requires the selected GLM header directory")
endif()
install(DIRECTORY "${LADYBYTE_GLM_INCLUDE_DIR}/glm"
    DESTINATION "${sdk}/modules/core/include"
    COMPONENT LadybytePortableSource PATTERN "CMakeLists.txt" EXCLUDE)
install(DIRECTORY "${LADYBYTE_GLM_INCLUDE_DIR}/glm"
    DESTINATION "${sdk}/android-source/modules/core/include"
    COMPONENT LadybyteAndroidSource PATTERN "CMakeLists.txt" EXCLUDE)
install(FILES modules/core/licenses/GLM.txt DESTINATION "${notices}/glm")
foreach(module css animation storage)
    install(DIRECTORY "modules/${module}" DESTINATION "${sdk}/modules"
        COMPONENT LadybytePortableSource PATTERN tests EXCLUDE)
endforeach()
install(FILES modules/graphics/include/ladybyte/graphics/color.h
    modules/graphics/include/ladybyte/graphics/canvas.h
    modules/graphics/include/ladybyte/graphics/image.h
    DESTINATION "${sdk}/modules/graphics/include/ladybyte/graphics" COMPONENT LadybytePortableSource)
install(DIRECTORY modules/text/include/ DESTINATION "${sdk}/modules/text/include" COMPONENT LadybytePortableSource)
install(FILES modules/ui/licenses/Unicode.txt DESTINATION "${notices}/unicode")
install(FILES modules/ui/licenses/Unicode.txt DESTINATION "${sdk}/modules/ui/licenses" COMPONENT LadybytePortableSource)
install(FILES modules/ui/src/css_values.cc modules/ui/src/bidi_ranges.inc
    DESTINATION "${sdk}/modules/ui/src" COMPONENT LadybytePortableSource)
# UIKit cross-compiles the same file implementation as the SDL platform
# target. The installed portable source payload must be self-contained;
# host headers/libraries in the SDK prefix cannot replace target headers.
install(FILES modules/platform/src/files/file.cc
    modules/platform/src/files/file_backend.h
    modules/platform/src/files/file_ios.mm
    DESTINATION "${sdk}/modules/platform/src/files" COMPONENT LadybytePortableSource)
install(FILES modules/platform/include/ladybyte/platform/file.h
    modules/platform/include/ladybyte/platform/error.h
    DESTINATION "${sdk}/modules/platform/include/ladybyte/platform" COMPONENT LadybytePortableSource)
install(DIRECTORY modules/ios DESTINATION "${sdk}/modules" COMPONENT LadybytePortableSource PATTERN __pycache__ EXCLUDE)
install(DIRECTORY modules/macos DESTINATION "${sdk}/modules" COMPONENT LadybytePortableSource PATTERN tests EXCLUDE)
install(DIRECTORY modules/web DESTINATION "${sdk}/modules" COMPONENT LadybytePortableSource
    PATTERN tests EXCLUDE PATTERN __pycache__ EXCLUDE)
install(DIRECTORY modules/ui/portable DESTINATION "${sdk}/modules/ui" COMPONENT LadybytePortableSource PATTERN tests EXCLUDE)
install(DIRECTORY modules/core DESTINATION "${sdk}/modules" COMPONENT LadybytePortableSource
    PATTERN tests EXCLUDE)
# Install the public UI header set as a tree rather than an allowlist.
# Portable conditional headers select the backend; headers do not imply
# that all desktop-only APIs are implemented on mobile or Web.
install(DIRECTORY modules/ui/include/ DESTINATION "${sdk}/modules/ui/include"
    COMPONENT LadybytePortableSource)
install(DIRECTORY tools/project tools/platforms DESTINATION "${sdk}/tools" PATTERN "gradlew" EXCLUDE)
install(PROGRAMS tools/platforms/android/gradlew DESTINATION "${sdk}/tools/platforms/android")
install(FILES tools/catalog.po tools/ladybyte tools/ios.py tools/macos.py tools/localization.py tools/splash.py tools/icons.py DESTINATION "${sdk}/tools")
file(RELATIVE_PATH sdk_relative "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}/cmake/Ladybyte")
configure_file(tools/launcher.in ladybyte @ONLY)
install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/ladybyte" DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(WIN32)
    install(FILES tools/ladybyte.cmd DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

# Android cross-compiles the ordinary native modules from this source payload
# with the NDK. Desktop archives cannot be reused for a different ABI.
set(android_source "${sdk}/android-source")
install(FILES CMakeLists.txt LICENSE DESTINATION "${android_source}" COMPONENT LadybyteAndroidSource)
install(DIRECTORY cmake DESTINATION "${android_source}" COMPONENT LadybyteAndroidSource
    PATTERN tests EXCLUDE)
foreach(module core resources animation css platform storage text graphics ui application assets)
    install(DIRECTORY "modules/${module}" DESTINATION "${android_source}/modules"
        COMPONENT LadybyteAndroidSource PATTERN tests EXCLUDE PATTERN examples EXCLUDE)
endforeach()
install(FILES tools/ladybyte tools/localization.py tools/catalog.po tools/splash.py tools/icons.py
    DESTINATION "${android_source}/tools" COMPONENT LadybyteAndroidSource)
install(FILES tools/android.py tools/android_deps.py tools/android_host_tools.py DESTINATION "${sdk}/tools" COMPONENT LadybyteAndroidSource)
install(DIRECTORY tools/android_text DESTINATION "${sdk}/tools" COMPONENT LadybyteAndroidSource)

# Source-only SQLite payload: the host library contains the compiled engine,
# but each target recompiles the verified amalgamation for its own ABI.
foreach(component_path IN ITEMS "${sdk}/modules/storage" "${sdk}/android-source/modules/storage")
    if(component_path MATCHES "/android-source/")
        set(storage_component LadybyteAndroidSource)
    else()
        set(storage_component LadybytePortableSource)
    endif()
    install(FILES "${LADYBYTE_SQLITE_SOURCE}/sqlite3.c" "${LADYBYTE_SQLITE_SOURCE}/sqlite3.h"
        DESTINATION "${component_path}/sqlite" COMPONENT ${storage_component})
endforeach()
install(FILES modules/storage/SQLite-NOTICE.txt DESTINATION "${notices}/SQLite")
