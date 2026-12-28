"""Reproduce an older Android project using host LBX without a target package.

This is a real CMake configuration and LBX translation regression. The
fixture isolates source registration from NDK/SDL/resource linking; it is
not an APK or Android ABI test.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ENGINE = Path(__file__).resolve().parents[1]


def exercise(root, lbxc, helper, project_helper):
    project = root / "AndroidLbxProbe"
    cli = [sys.executable, ENGINE / "tools/ladybyte"]
    subprocess.run([*cli, "create", project], check=True)
    subprocess.run([*cli, "add", "--platforms", "android"], cwd=project, check=True)
    # The user's pre-existing project did not include LBXFunctions.cmake.
    # Exercise exactly that entry point using only the two CLI cache paths.
    (project / "ui/App.lbx").write_text("int answer() { return 42; }\n")
    sysroot = root / "target-root"
    lib = sysroot / "usr/lib/probe-abi/libc++_shared.so"
    lib.parent.mkdir(parents=True)
    lib.touch()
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
add_library(ladybyte::ladybyte INTERFACE IMPORTED)
add_library(SDL3::SDL3 SHARED IMPORTED)
set_target_properties(SDL3::SDL3 PROPERTIES IMPORTED_LOCATION "{lib.as_posix()}"
    IMPORTED_IMPLIB "{lib.as_posix()}")
function(ladybyte_add_resources)
endfunction()
include("{project_helper.as_posix()}")
add_library(AndroidLbxProbe SHARED src/application.cpp)
ladybyte_configure_project(TARGET AndroidLbxProbe MANIFEST ladybyte.toml)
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
            f"-DLBX_HOST_COMPILER={lbxc}", f"-DLADYBYTE_HOST_LBPACK={lbxc}",
            f"-DLADYBYTE_LBX_FUNCTIONS={helper}"]
    configured = subprocess.run(args, env=env, text=True, capture_output=True)
    if configured.returncode:
        raise RuntimeError(configured.stdout + configured.stderr)
    generated = Path((build / "generated-dir.txt").read_text())
    output = generated / "ui/App.lbx.cc"
    subprocess.run(["cmake", "--build", build, "--target", output.relative_to(build).as_posix()], check=True, env=env)
    assert "return 42" in output.read_text(), output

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
    print("Android host LBX CMake configuration and translation passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lbxc", type=Path)
    parser.add_argument("lbx_functions", type=Path)
    parser.add_argument("--project-helper", type=Path, default=ENGINE / "cmake/LadybyteProject.cmake")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="Ladybyte-Android-LBX-") as work:
        exercise(Path(work).resolve(), args.lbxc.resolve(), args.lbx_functions.resolve(),
                 args.project_helper.resolve())
