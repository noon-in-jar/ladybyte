"""Exercise the universal Windows installer without building the dependency stack."""
from pathlib import Path
import shutil
import subprocess
import tempfile


def run(root, *args):
    subprocess.run(args, cwd=root, check=True)


def exercise(root):
    repo = Path(__file__).resolve().parents[1]
    for name in ("CMakePresets.json", "tools/build-windows.cmd", "tools/ladybyte-universal.cmd",
                 "cmake/WindowsUniversal.cmake", "cmake/WindowsDependencies.cmake",
                 "cmake/InstallUniversal.cmake.in", "cmake/UniversalConfig.cmake"):
        (root / name).parent.mkdir(exist_ok=True)
        shutil.copy(repo / name, root / name)

    (root / "CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 4.0)
if(LADYBYTE_WINDOWS_UNIVERSAL)
    project(Universal LANGUAGES NONE)
    include(cmake/WindowsUniversal.cmake)
    return()
endif()
project(Child VERSION 0.1.0 LANGUAGES CXX)
include(CMakePackageConfigHelpers)
include(cmake/WindowsDependencies.cmake)
ladybyte_windows_architecture(arch)
if(NOT LADYBYTE_WINDOWS_DEPS_ROOT STREQUAL "${CMAKE_SOURCE_DIR}/deps ${arch}")
    message(FATAL_ERROR "Wrong dependency prefix for ${arch}")
endif()
add_library(ladybyte STATIC child.cpp)
install(TARGETS ladybyte EXPORT Targets)
install(EXPORT Targets FILE LadybyteConfig.cmake NAMESPACE ladybyte:: DESTINATION lib/cmake/Ladybyte)
write_basic_package_version_file(LadybyteConfigVersion.cmake COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
""")
    (root / "child.cpp").write_text("int width() { return sizeof(void*); }")
    preset = "windows-universal-release"
    run(root, "cmake", "--preset", preset,
        f"-DLADYBYTE_WINDOWS_DEPS_ROOT_X86={root}/deps x86",
        f"-DLADYBYTE_WINDOWS_DEPS_ROOT_X64={root}/deps x64")
    run(root, "cmake", "--build", "--preset", preset)
    run(root, "cmake", "--install", root / "build" / preset, "--prefix", root / "stage")
    prefix = (root / "stage").rename(root / "relocated sdk")
    app = root / "consumer"
    app.mkdir()
    (app / "CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 4.0)
project(Consumer LANGUAGES CXX)
find_package(Ladybyte 0.1 CONFIG REQUIRED)
add_executable(check_width main.cpp)
target_link_libraries(check_width PRIVATE ladybyte::ladybyte)
""")
    (app / "main.cpp").write_text("int width(); int main() { return width() != sizeof(void*); }")
    for arch in ("Win32", "x64"):
        run(app, "cmake", "-S", ".", "-B", arch, "-A", arch, f"-DCMAKE_PREFIX_PATH={prefix}")
        run(app, "cmake", "--build", arch, "--config", "Release")
        run(app, app / arch / "Release/check_width.exe")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="Universal SDK ") as work:
        exercise(Path(work))
