"""Compile/link discovered C++ UI files with real LBX and the project helper.

The fixture isolates source registration from graphics/asset dependencies; it
uses the native C++ compiler, the real CLI, CMake and LBX rather than mocking
source registration or the linker. The full SDK/project tests exercise the
normal application build separately.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


ENGINE = Path(__file__).resolve().parents[1]
CLI = [sys.executable, ENGINE / "tools/ladybyte"]
HOST = {"win32": "windows", "darwin": "mac", "linux": "linux"}[sys.platform]


def run(*args, cwd=None, env=None):
    subprocess.run(args, cwd=cwd, env=env, check=True)


def exercise(root, lbxc, lbx_functions):
    project = root / "SourceProbe"
    run(*CLI, "create", project)
    manifest = project / "ladybyte.toml"
    # Use a non-default UI directory, including an overlapping project build
    # folder. Generated and retired files must never be treated as UI sources.
    manifest.write_text(manifest.read_text().replace('"ui"', '"views"')
                        .replace("ui/App.lbx", "views/App.lbx")
                        .replace('build = "build"', 'build = "views/build"'))
    views = project / "views"
    (project / "ui").rename(views)
    shutil.rmtree(views / "components")
    (views / "nested").mkdir()
    (views / "build").mkdir()
    (views / "build/not_a_source.cpp").write_text('#error build artifact must not compile\n')
    (views / "build/not_a_header.lbxh").write_text('this is not an LBX header <\n')
    (views / "Probe.lbxh").write_text('''#pragma once
inline int Value() { return 7; }
inline int fromMarkup() { return <Value/>; }
''')
    (views / "App.lbx").write_text('''int discovered(); int explicitSource(); int extra();
int entry() { return discovered() + explicitSource() + extra(); }
''')
    (views / "Discovered.cpp").write_text('''#include "Probe.lbxh"
int discovered() { return fromMarkup(); }
''')
    (views / "nested/Explicit.cc").write_text('''#ifndef EXPLICIT_OPTION
#error explicit per-file CMake setting was lost
#endif
int explicitSource() { return 2; }
''')
    (views / "Extra.cxx").write_text('''#include <Probe.lbxh>
int extra() { return fromMarkup() - 6; }
''')
    main = project / "src/main.cpp"
    main.write_text('int entry(); int main() { return entry() != 10; }\n')
    (project / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 4.0)
project(SourceProbe LANGUAGES CXX)
# Isolate this CMake source-registration regression from unrelated SDK modules.
add_library(ladybyte::ladybyte INTERFACE IMPORTED)
add_library(SDL3::SDL3 INTERFACE IMPORTED)
function(ladybyte_add_resources)
endfunction()
include("{(ENGINE / 'cmake/LadybyteProject.cmake').as_posix()}")
include("{lbx_functions.as_posix()}")
add_executable(SourceProbe views/nested/../nested/Explicit.cc)
set_source_files_properties(views/nested/../nested/Explicit.cc PROPERTIES COMPILE_DEFINITIONS EXPLICIT_OPTION)
ladybyte_configure_project(TARGET SourceProbe MANIFEST ladybyte.toml)
''')
    env = dict(os.environ, LBX_HOST_COMPILER=str(lbxc))
    build = views / "build" / HOST / "Debug"
    binary = build / ("SourceProbe.exe" if os.name == "nt" else "SourceProbe")
    run(*CLI, "build", cwd=project, env=env)
    run(binary)
    db = build / "compile_commands.json"

    def sources():
        return [Path(row["file"]).name for row in json.loads(db.read_text())]

    current = sources()
    for name in ("App.lbx.cc", "Discovered.cpp", "Explicit.cc", "Extra.cxx", "main.cpp"):
        assert current.count(name) == 1, current
    assert "not_a_source.cpp" not in current
    assert not list(build.rglob("not_a_header.lbxh"))
    # The next ordinary CMake build sees new/removed files automatically.
    added = views / "nested/Added.cpp"
    added.write_text('int added() { return 42; }\n')
    run("cmake", "--build", build)
    assert sources().count("Added.cpp") == 1
    added.unlink()
    run("cmake", "--build", build)
    assert "Added.cpp" not in sources()
    # LBXH-only projects register their headers without an LBX translation unit.
    manifest.write_text(manifest.read_text().replace('entry = "views/App.lbx"\n', ''))
    main.write_text('int discovered(); int explicitSource(); int extra();\n'
                    'int main() { return discovered() + explicitSource() + extra() != 10; }\n')
    run(*CLI, "build", cwd=project, env=env)
    run(binary)
    assert "App.lbx.cc" not in sources()
    assert sources().count("Discovered.cpp") == 1
    # Pure C++ still works after removing the last LBXH file.
    (views / "Probe.lbxh").unlink()
    (views / "Discovered.cpp").write_text('int discovered() { return 7; }\n')
    (views / "Extra.cxx").write_text('int extra() { return 1; }\n')
    run(*CLI, "build", cwd=project, env=env)
    run(binary)
    assert sources().count("Explicit.cc") == 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("lbxc", type=Path)
    parser.add_argument("lbx_functions", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="Ladybyte UI source probe ") as work:
        exercise(Path(work).resolve(), args.lbxc.resolve(), args.lbx_functions.resolve())
    print("UI source discovery, explicit-source deduplication and LBX/pure C++ linking passed")
