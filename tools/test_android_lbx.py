"""Reproduce an older Android project using host LBX without a target package.

This is a real CMake configuration, LBX translation and resource packing
regression. Only the target libraries are isolated from NDK/SDL linking;
the actual project helpers and native tools are used. It is not an APK
or Android ABI test.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ENGINE = Path(__file__).resolve().parents[1]


def exercise(root, lbxc, helper, lbpack, project_helper):
    project = root / "AndroidLbxProbe"
    cli = [sys.executable, ENGINE / "tools/ladybyte"]
    subprocess.run([*cli, "create", project], check=True)
    subprocess.run([*cli, "add", "--platforms", "android"], cwd=project, check=True)
    # The user's pre-existing project did not include LBXFunctions.cmake.
    # Exercise exactly that entry point using the CLI's host-tool cache paths.
    (project / "ui/App.lbx").write_text("int answer() { return 42; }\n")
    sysroot = root / "target-root"
    lib = sysroot / "usr/lib/probe-abi/libc++_shared.so"
    lib.parent.mkdir(parents=True)
    lib.touch()
    fixture = root / "android-source-fixture"
    (fixture / "cmake").mkdir(parents=True)
    (fixture / "cmake/AndroidDependencies.cmake").touch()
    sdl = root / "sdl-fixture"
    sdl.mkdir()
    (sdl / "CMakeLists.txt").touch()
    # Isolate native library linking, but require the real SDK helper to
    # configure the source tree with the Android-specific build options.
    (fixture / "CMakeLists.txt").write_text(f'''if(NOT CMAKE_POSITION_INDEPENDENT_CODE OR BUILD_SHARED_LIBS
   OR LADYBYTE_BUILD_LBX OR LADYBYTE_BUILD_LBPACK OR LADYBYTE_BUILD_I18N OR LADYBYTE_BUILD_L10N
   OR NOT CMAKE_DISABLE_FIND_PACKAGE_SDL3 OR NOT CMAKE_DISABLE_FIND_PACKAGE_libuv
   OR NOT CMAKE_DISABLE_FIND_PACKAGE_zstd
   OR NOT FETCHCONTENT_SOURCE_DIR_SDL3 STREQUAL "{sdl.as_posix()}")
    message(FATAL_ERROR "Android source settings were not initialized")
endif()
add_library(ladybyte-fixture INTERFACE)
add_library(ladybyte::ladybyte ALIAS ladybyte-fixture)
add_library(resources-fixture INTERFACE)
add_library(ladybyte::resources ALIAS resources-fixture)
add_library(SDL3::SDL3 SHARED IMPORTED GLOBAL)
set_target_properties(SDL3::SDL3 PROPERTIES IMPORTED_LOCATION "{lib.as_posix()}"
    IMPORTED_IMPLIB "{lib.as_posix()}")
''')
    (project / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 4.0)
project(AndroidLbxProbe LANGUAGES CXX)
# Model NDK find-root behavior after host compiler detection, so this test
# runs on Windows/macOS/Linux without pretending to compile Android code.
set(ANDROID TRUE)
set(ANDROID_ABI armeabi-v7a)
set(CMAKE_CROSSCOMPILING TRUE)
set(CMAKE_SYSROOT "{sysroot.as_posix()}")
set(CMAKE_LIBRARY_ARCHITECTURE probe-abi)
set(CMAKE_FIND_ROOT_PATH "{sysroot.as_posix()}")
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
include("{project_helper.as_posix()}")
add_library(AndroidLbxProbe SHARED src/application.cpp)
ladybyte_configure_project(TARGET AndroidLbxProbe MANIFEST ladybyte.toml)
# New templates can call this explicitly too; the source tree must not
# be added twice when the project helper already prepared it.
ladybyte_prepare_android()
get_target_property(generated AndroidLbxProbe LBX_GENERATED_DIR)
if(NOT generated)
    message(FATAL_ERROR "Host LBX did not register generated sources")
endif()
file(WRITE "${{CMAKE_BINARY_DIR}}/generated-dir.txt" "${{generated}}")
''')
    env = dict(os.environ)
    env.pop("LBX_HOST_COMPILER", None)
    env.pop("LBX_DIR", None)
    env.pop("CMAKE_PREFIX_PATH", None)
    build = root / "build"
    args = ["cmake", "-S", project, "-B", build, "-G", "Ninja",
            f"-DLADYBYTE_SOURCE_DIR={fixture}", f"-DLADYBYTE_ANDROID_SDL_SOURCE={sdl}",
            f"-DLBX_HOST_COMPILER={lbxc}", f"-DLADYBYTE_HOST_LBPACK={lbpack}",
            f"-DLADYBYTE_LBX_FUNCTIONS={helper}"]
    configured = subprocess.run(args, env=env, text=True, capture_output=True)
    if configured.returncode:
        raise RuntimeError(configured.stdout + configured.stderr)
    generated = Path((build / "generated-dir.txt").read_text())
    wrapper = build / "AndroidLbxProbe-android-entry.cpp"
    assert wrapper.is_file(), wrapper
    assert (generated / "src/main.cpp").as_posix() in wrapper.read_text(), wrapper
    output = generated / "ui/App.lbx.cc"
    subprocess.run(["cmake", "--build", build, "--target", output.relative_to(build).as_posix()], check=True, env=env)
    assert "return 42" in output.read_text(), output
    subprocess.run(["cmake", "--build", build, "--target", "AndroidLbxProbe-resources"],
                   check=True, env=env)
    resources = build / "resources"
    for filename in ("resources.cpp", "resources.lbc", "styles.lbp", "install-resources.cmake"):
        assert (resources / filename).stat().st_size > 0, resources / filename
    stage = root / "resource-install"
    subprocess.run(["cmake", f"-DCMAKE_INSTALL_PREFIX={stage}", "-P", resources / "install-resources.cmake"],
                   check=True, env=env)
    for filename in ("resources.lbc", "styles.lbp"):
        assert (stage / "bin/resources" / filename).read_bytes() == (resources / filename).read_bytes()

    # Incorrect explicit paths must explain that the host helper is missing
    # rather than falling back to a package search through the target sysroot.
    bad = [*args[:-1], f"-DLADYBYTE_LBX_FUNCTIONS={root / 'missing.cmake'}"]
    result = subprocess.run(bad, env=env, text=True, capture_output=True)
    assert result.returncode and "LADYBYTE_LBX_FUNCTIONS" in result.stderr, result.stdout + result.stderr
    assert "LBXConfig.cmake" not in result.stderr, result.stderr
    no_helper = [*args[:-1], "-DLADYBYTE_LBX_FUNCTIONS="]
    result = subprocess.run(no_helper, env=env, text=True, capture_output=True)
    assert result.returncode and "Cross-compiled Ladybyte projects require host LBX" in result.stderr, result.stdout + result.stderr
    assert "LBXConfig.cmake" not in result.stderr, result.stderr
    print("Android host LBX configuration, translation, resource packing and resource installation passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lbxc", type=Path)
    parser.add_argument("lbx_functions", type=Path)
    parser.add_argument("lbpack", type=Path)
    parser.add_argument("--project-helper", type=Path, default=ENGINE / "cmake/LadybyteProject.cmake")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="Ladybyte-Android-LBX-") as work:
        exercise(Path(work).resolve(), args.lbxc.resolve(), args.lbx_functions.resolve(),
                 args.lbpack.resolve(), args.project_helper.resolve())
