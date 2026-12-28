"""Real NDK regression for the SDLActivity dynamic entry point.

Run with an installed NDK, pinned SDL checkout, and native LBX compiler.
The small libraries isolate entry registration/export from the UI stack;
they are not APK/device tests.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

import android

ENGINE = Path(__file__).resolve().parents[1]
SAMPLES = {
    "argc": 'int main(int argc, char** argv) { return argc && argv ? answer() : 1; }',
    "no-args": 'int main() { return answer(); }',
    "sdl": '#include <SDL3/SDL_main.h>\nint main(int argc, char** argv) { return argc && argv ? answer() : 1; }',
    "explicit": '#include <SDL3/SDL_main.h>\n#undef main\nextern "C" int SDL_main(int, char**) { return answer(); }',
}


def exercise(path, ndk, sdl, lbxc, helper, abis):
    source = path / "source"
    source.mkdir()
    (source / "src").mkdir()
    (source / "ui").mkdir()
    (source / "ui/App.lbx").write_text("int answer() { return 42; }\n")
    (source / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 4.0)
project(AndroidEntryProbe LANGUAGES CXX)
include("{(ENGINE / "cmake/LadybyteProject.cmake").as_posix()}")
include("{helper.as_posix()}")
add_library(Probe SHARED src/main.cpp)
set_target_properties(Probe PROPERTIES OUTPUT_NAME main CXX_VISIBILITY_PRESET hidden)
target_include_directories(Probe PRIVATE "{(sdl / "include").as_posix()}")
target_compile_definitions(Probe PRIVATE LB_ENTRY_TEST)
set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS LB_ENTRY_FILE)
set(LBX_HOST_COMPILER "{lbxc.as_posix()}")
lbx_add_sources(Probe PROFILE ladybyte ui/App.lbx)
_ladybyte_android_entry(Probe "${{CMAKE_CURRENT_SOURCE_DIR}}/src/main.cpp")
''')
    for abi in abis:
        for name, body in SAMPLES.items():
            (source / "src/main.cpp").write_text(
                "#ifndef LB_ENTRY_TEST\n#error Target definition lost\n#endif\n"
                "#ifndef LB_ENTRY_FILE\n#error Entry source definition lost\n#endif\n"
                "int answer();\n" + body + "\n")
            build = path / abi / name
            subprocess.run(["cmake", "-S", source, "-B", build, "-G", "Ninja",
                f"-DCMAKE_TOOLCHAIN_FILE={ndk / 'build/cmake/android.toolchain.cmake'}",
                f"-DANDROID_ABI={abi}", "-DANDROID_PLATFORM=android-28",
                "-DANDROID_STL=c++_shared", "-DCMAKE_BUILD_TYPE=Release"], check=True)
            subprocess.run(["cmake", "--build", build], check=True)
            library = build / "libmain.so"
            android.verify_elf(library.read_bytes(), abi, str(library))
            android.verify_android_entry(library, ndk, os.environ)
            print(f"{abi}: {name} exports SDL_main", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ndk", type=Path, required=True)
    parser.add_argument("--sdl", type=Path, required=True)
    parser.add_argument("--lbxc", type=Path, required=True)
    parser.add_argument("--lbx-functions", type=Path, required=True)
    parser.add_argument("--abi", action="append")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="LadybyteAndroidEntry-") as work:
        exercise(Path(work).resolve(), args.ndk.resolve(), args.sdl.resolve(),
                 args.lbxc.resolve(), args.lbx_functions.resolve(), android.selected_abis(args.abi))
