"""Install a built SDK into scratch space and exercise its public interfaces."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import struct
import sys
import tempfile
import zipfile


def run(*args, cwd=None, fail=False):
    result = subprocess.run(args, cwd=cwd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if bool(result.returncode) != fail:
        raise RuntimeError(f"{args}\n{result.stdout}")
    return result.stdout


def assert_pe_architecture(path, arch):
    # The COFF machine field is architecture-specific, not the host Python
    # pointer size (an x64 host legitimately produces and runs x86 binaries).
    machine = {"x86": 0x014C, "x64": 0x8664}[arch]
    with path.open("rb") as stream:
        assert stream.read(2) == b"MZ", path
        stream.seek(0x3C)
        header = struct.unpack("<I", stream.read(4))[0]
        stream.seek(header)
        assert stream.read(4) == b"PE\0\0", path
        actual = struct.unpack("<H", stream.read(2))[0]
    assert actual == machine, (path, hex(actual), arch)


def consumer(root, prefix, component="", fail=False):
    root.mkdir()
    target = component or "ladybyte"
    components = " COMPONENTS " + component if component else ""
    (root / "CMakeLists.txt").write_text(f"""cmake_minimum_required(VERSION 4.0)
project(MyApp LANGUAGES CXX)
find_package(Ladybyte CONFIG REQUIRED{components})
add_executable(MyApp main.cpp)
target_link_libraries(MyApp PRIVATE ladybyte::{target})
ladybyte_copy_runtime_dlls(MyApp)
""")
    if not component:
        (root / "main.cpp").write_text("""#include <ladybyte/text.h>
int main() {
    ladybyte::text::TextLayoutEngine engine;
    return engine.layout("Ladybyte").size.width > 0 ? 0 : 1;
}
""")
    else:
        (root / "main.cpp").write_text("""#include <ladybyte/core/events/event_bus.h>
int main() {
    ladybyte::core::EventBus bus;
    bus.dispatch();
}
""")
    run("cmake", "-S", root, "-B", root / "build", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_PREFIX_PATH={prefix}", fail=fail)
    if not fail:
        run("cmake", "--build", root / "build", "--config", "Release")
        run(root / "build" / ("MyApp.exe" if os.name == "nt" else "MyApp"))


def assert_mobile_sources(prefix):
    # Both mobile builds are independent cross-compiles, not consumers of
    # the desktop platform archive. Verify their installed source closures.
    configs = list(prefix.rglob("LadybyteConfig.cmake"))
    assert len(configs) == 1, configs
    sdk = configs[0].parent
    source = Path(__file__).resolve().parents[1]
    android_project = sdk / "android-source/cmake/LadybyteProject.cmake"
    assert android_project.read_bytes() == (source / "cmake/LadybyteProject.cmake").read_bytes()
    android_resources = "modules/resources/cmake/LadybyteResources.cmake"
    assert (sdk / "android-source" / android_resources).read_bytes() == (source / android_resources).read_bytes()
    for name in ("android.py", "android_deps.py", "android_host_tools.py"):
        assert (sdk / "tools" / name).read_bytes() == (source / "tools" / name).read_bytes()
    for relative in ("gradlew", "gradlew.bat", "gradle/wrapper/gradle-wrapper.jar",
                     "gradle/wrapper/gradle-wrapper.properties", "gradle/wrapper/LICENSE-Gradle.txt"):
        installed = sdk / "tools/platforms/android" / relative
        assert installed.read_bytes() == (source / "tools/platforms/android" / relative).read_bytes(), installed
    if os.name != "nt":
        assert os.access(sdk / "tools/platforms/android/gradlew", os.X_OK)
    shared = ("platform/src/files/file.cc", "platform/src/files/file_backend.h",
              "platform/src/files/file_ios.mm", "platform/include/ladybyte/platform/file.h",
              "platform/include/ladybyte/platform/error.h")
    for relative in shared:
        original = (source / "modules" / relative).read_bytes()
        for modules in (sdk / "modules", sdk / "android-source/modules"):
            installed = modules / relative
            assert installed.is_file(), f"Missing mobile file source: {installed}"
            assert installed.read_bytes() == original, installed
    for relative in ("platform/CMakeLists.txt", "platform/src/backends/sdl3/file_native.cc"):
        installed = sdk / "android-source/modules" / relative
        assert installed.read_bytes() == (source / "modules" / relative).read_bytes(), installed
    assert (sdk / "modules/ios/CMakeLists.txt").read_bytes() == (source / "modules/ios/CMakeLists.txt").read_bytes()
    for original in (source / "modules/ui/include").rglob("*"):
        if original.is_file():
            installed = sdk / "modules/ui/include" / original.relative_to(source / "modules/ui/include")
            assert installed.is_file(), f"Missing portable UI header: {installed}"
            assert original.read_bytes() == installed.read_bytes(), installed
    # The source SDK must work without the host's Homebrew/system GLM package.
    for header in ("glm.hpp", "gtc/quaternion.hpp", "detail/setup.hpp"):
        portable = sdk / "modules/core/include/glm" / header
        android = sdk / "android-source/modules/core/include/glm" / header
        assert portable.is_file() and android.is_file(), header
        assert portable.read_bytes() == android.read_bytes(), header



def exercise(root, args):
    stage = root / "stage"
    run("cmake", "--install", args.build, "--prefix", stage, "--config", "Release")
    if args.windows_arch:
        assert_pe_architecture(stage / "bin/lbxc.exe", args.windows_arch)
        deps = list((stage / "lib/cmake/Ladybyte/deps/windows/bin").glob("*.dll"))
        assert deps, "Windows SDK contains no dependency DLLs"
        for dll in deps:
            assert_pe_architecture(dll, args.windows_arch)
    if "SDL3_BINARY_DIR:STATIC=" in (args.build / "CMakeCache.txt").read_text():
        assert any(stage.rglob("SDL3Config.cmake")), "SDK is missing the fetched SDL3 package"
    assert_mobile_sources(stage)
    consumer(root / "plain", stage)
    prefix = stage.rename(root / "moved sdk")
    assert_mobile_sources(prefix)
    consumer(root / "moved", prefix)
    consumer(root / "module", prefix, "core")
    consumer(root / "unknown", prefix, "unknown", fail=True)
    if args.l10n:
        consumer(root / "localized", prefix, "l10n")
    for path in prefix.rglob("LadybyteTargets*.cmake"):
        for forbidden in (args.build.as_posix(), Path(__file__).resolve().parents[1].as_posix(), "_deps/"):
            assert forbidden not in path.read_text(), path
    assert (prefix / "include/ladybyte/core/export.h").exists()
    assert (prefix / "share/licenses/Ladybyte/LICENSE").exists()
    if args.web:
        # Source Web builds can consume installed host tools without a
        # sibling LBX checkout or lbxc on PATH.
        engine = Path(__file__).resolve().parents[1]
        toolchain = runpy.run_path(str(engine / "tools/ladybyte"))["emscripten_toolchain"]()
        web = root / "source-web"
        run("cmake", "-S", engine / "examples/web", "-B", web, "-G", "Ninja",
            "-DLADYBYTE_WEB=ON", f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
            f"-DLADYBYTE_LBX_SOURCE_DIR={root / 'missing'}", f"-DCMAKE_PREFIX_PATH={prefix}")
        run("cmake", "--build", web, "--target", "Counter")
        assert (web / "site/app.wasm").read_bytes().startswith(b"\0asm")
    os.environ["PATH"] = str(prefix / "bin") + os.pathsep + os.environ["PATH"]
    cli = shutil.which("ladybyte")
    assert cli and Path(cli).parent == prefix / "bin"
    project = root / "my-application"
    run(cli, "--help")
    run(cli, "create", project, "--name", "MyApp")
    native = {"win32":"windows", "darwin":"mac", "linux":"linux"}[sys.platform]
    debug = project / "build" / native / "Debug"
    binary = "MyApp.exe" if os.name == "nt" else "MyApp"
    run(cli, "add", "--platforms", "windows,mac,linux,android,ios,web", cwd=project)
    run(cli, "remove", "--platform", "web", cwd=project)
    run(cli, "build", "--web", fail=True, cwd=project)
    run(cli, "add", "--platform", "web", cwd=project)
    os.environ["CMAKE_PREFIX_PATH"] = str(prefix)
    run("cmake", "--preset", "dev", cwd=project)
    run("cmake", "--build", "--preset", "dev", cwd=project)
    # First build and run the actual unchanged generated feature lab.
    assert "loose" in run(debug / binary, "--smoke", cwd=root)
    if args.web:
        run(cli, "check", "--web", cwd=project)
    # The same generated project must link ordinary UI C++ on native and Web.
    (project / "ui/SharedProbe.cpp").write_text('''#include <string>
namespace project_MyApp { std::string sourceProbe() { return "UI source"; } }
''')
    entry = project / "ui/App.lbx"
    entry.write_text(entry.read_text().replace("namespace project_MyApp {",
        "namespace project_MyApp {\n  std::string sourceProbe();")
        .replace("<Badge />", "<Label>{sourceProbe()}</Label><Badge />"))
    run("cmake", "--build", "--preset", "dev", cwd=project)
    alternate = project / "custom.toml"
    alternate.write_text((project / "ladybyte.toml").read_text().replace("hot_reload = true", "hot_reload = false"))
    run(cli, "check", "--manifest", alternate, cwd=root)
    generated = debug / "generated/MyApp/Debug/ladybyte/project.h"
    assert "reload = 0" in generated.read_text()
    run(cli, "check", cwd=project)
    assert "reload = 1" in generated.read_text()
    assert "loose" in run(debug / binary, "--smoke", cwd=root)
    assert "App.lbx.cc" in (debug / "compile_commands.json").read_text()
    native_sources = [Path(row["file"]).name for row in json.loads((debug / "compile_commands.json").read_text())]
    assert native_sources.count("SharedProbe.cpp") == 1
    if args.l10n:
        run(cli, "add", "--features", "l10n", cwd=project)
        run(cli, "build", "--web", cwd=project, fail=True)
        run(cli, "check", cwd=project)
        if native == "linux":
            assert (debug / "locales/MyApp/en_US/LC_MESSAGES/application.mo").exists()
        run(cli, "remove", "--features", "i18n,l10n", cwd=project)
    run(cli, "package", "--config", "Release", cwd=project)
    release = debug.parent / "Release"
    assert "lb_l10n" not in (release / "build.ninja").read_text()
    with zipfile.ZipFile(project / "dist" / native / "Release/MyApp.zip") as archive:
        assert "bin/resources/styles.lbp" in archive.namelist()
        assert not any(n.endswith((".index", ".toml", ".cpp")) for n in archive.namelist())
        archive.extractall(root / "unpacked")
    app = root / "unpacked/bin" / binary
    app.chmod(0o755)
    if args.windows_arch:
        assert_pe_architecture(app, args.windows_arch)
        dlls = list(app.parent.glob("*.dll"))
        assert dlls, "Packaged Windows application contains no dependency DLLs"
        for dll in dlls:
            assert_pe_architecture(dll, args.windows_arch)
    assert "packaged" in run(app, "--smoke", cwd=root)
    if args.web:
        run(cli, "check", "--web", cwd=project)
        web_sources = [Path(row["file"]).name for row in json.loads((project / "build/web/Debug/compile_commands.json").read_text())]
        assert web_sources.count("SharedProbe.cpp") == 1
        run(cli, "package", "--platform", "web", cwd=project)
        with zipfile.ZipFile(project / "dist/web/Release/MyApp.zip") as archive:
            assert archive.read("app.wasm").startswith(b"\0asm")
            assert b"padding: 24px" in archive.read("resources.json")
            assert {"app.js", "dom.js", "index.html"} <= set(archive.namelist())
    run(cli, "clean", cwd=project)
    assert not (debug / binary).exists()
    assert (debug.parent / "Release" / binary).exists()
    if args.web:
        assert (project / "build/web/Debug/site/app.wasm").exists()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--web", action="store_true")
    parser.add_argument("--l10n", action="store_true")
    parser.add_argument("--windows-arch", choices=("x86", "x64"))
    with tempfile.TemporaryDirectory(prefix="Ladybyte test ") as work:
        for key in ("LADYBYTE_SOURCE_DIR", "Ladybyte_DIR", "LADYBYTE_LBX_SOURCE_DIR", "LBX_HOST_COMPILER"):
            os.environ.pop(key, None)
        os.environ.update(SDL_VIDEODRIVER="dummy", XDG_DATA_HOME=work)
        exercise(Path(work).resolve(), parser.parse_args())
    print("Installed SDK and generated project passed")
