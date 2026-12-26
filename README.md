# Ladybyte

## Development Philosophy

Ladybyte follows a human-driven development philosophy,
prioritizing technical understanding, correctness,
simplicity, and long-term maintainability.

All contributions are expected to follow the
[Development Principles](DEVELOPMENT.md).

## Project tools

Install the native CMake SDK with Python 3.11+, CMake 4, Ninja, a
C++23 toolchain and the dependencies below. For generated applications
clone [LBX](https://github.com/noon-in-jar/lbx) beside Ladybyte first.

```sh
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/SDKs/Ladybyte" -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF
cmake --build build/sdk --config Release
cmake --install build/sdk --config Release
export PATH="$HOME/SDKs/Ladybyte/bin:$PATH"
ladybyte create my-application --name MyApp
cd my-application
ladybyte check
ladybyte package --config Release
```

See the [project manual](docs/manual/application/Projects.md) for Windows
PowerShell, Linux and macOS instructions, optional localization and target
limitations. See the [styled LBX recipe](docs/cookbook/Projects.md) and
[Web guide](docs/manual/application/Web.md) for the shared Counter.

## Linking Ladybyte

Set CMAKE_PREFIX_PATH to the installed prefix in a CMake 4 project.

```cmake
find_package(Ladybyte CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE ladybyte::ladybyte)
```

With Ladybyte checked out in `external/ladybyte`, link all modules through
a single CMake target.

```cmake
add_subdirectory(external/ladybyte)
target_link_libraries(my_app PRIVATE ladybyte::ladybyte)
```

You can also link individual modules.

- [Core](modules/core/README.md) provides `ladybyte::core`.
- [Internationalization](docs/manual/localization/Internationalization.md) and [localization](docs/manual/localization/Localization.md) provide optional ICU and gettext support. See the [multilingual example](docs/cookbook/Localization.md).
- [Resources](docs/manual/resources/Resources.md) provides `ladybyte::resources`, `ladybyte::assets` and `lbpack`.
- [CSS](modules/css/README.md) provides `ladybyte::css` for standalone CSS and limited SCSS parsing.
- [Platform](modules/platform/README.md) provides `ladybyte::platform`.
- [Graphics](modules/graphics/README.md) provides `ladybyte::graphics` for SDL3 window surfaces.
- [Text](docs/ui.md) provides `ladybyte::text` for UTF-8 layout.
- [UI](docs/ui.md) provides `ladybyte::ui` for window-independent widgets.
- [LBX](https://github.com/noon-in-jar/lbx) provides the optional C++23 markup compiler `lbxc`. Ladybyte uses `lbx_add_sources` with `PROFILE ladybyte`. Clone it beside Ladybyte as `../lbx` for generated projects and `LADYBYTE_BUILD_LBX=ON` builds, or pass `-DLADYBYTE_LBX_SOURCE_DIR=/path/to/lbx` to CMake.
- [Application](docs/ui.md) provides `ladybyte::application` for event-driven windows.

CMake uses installed packages when available and fetches missing Zstandard
(v1.5.7), toml++ (v3.4.0), libuv (v1.51.0) and FreeType (2.13.3) sources
with Git. Only native builds with `lbpack` enabled need toml++
(`-DLADYBYTE_BUILD_LBPACK=OFF` disables the tool).

The aggregate build uses PangoCairo (Pango 1.50+), Cairo, GLib/GObject
and HarfBuzz. CMake checks pkg-config and installed SDKs. Set
`-DCMAKE_PREFIX_PATH=<sdk-prefix>` for a nonstandard installation.
Pango font file registration requires 1.56+.

On Windows, use the matching x86 or x64 MSVC developer shell and the
Windows Ninja presets. See [the SDK installation guide](docs/manual/application/Projects.md#install-the-sdk).
Ladybyte builds Pango and its complete supporting stack with the pinned
[Gvsbuild 2026.12.0 source recipes](https://github.com/wingtk/gvsbuild/releases/tag/2026.12.0).
Gvsbuild handles Meson, Cairo, GLib, HarfBuzz, fontconfig and FreeType;
no x64-only archive or independent Pango-only Meson invocation is used.
The same builder supplies ICU for optional internationalization/localization.
Install Python 3.11+, Git, CMake 4, Ninja and Visual Studio C++ tools.
The first dependency build downloads Gvsbuild into a local Python environment
and sets up a private [MSYS2 archive](https://www.msys2.org/docs/installer/)
under the build directory. No system MSYS2 installation is required.

For one relocatable Windows SDK with automatic x86/x64 selection, run
these commands from PowerShell on an x64 host with the sibling LBX checkout.

```powershell
cmake --preset windows-universal-release
cmake --build --preset windows-universal-release
cmake --install build/windows-universal-release
```

Set `CMAKE_PREFIX_PATH` to the installed root (`$HOME/SDKs/Ladybyte` by
default). See the [Windows SDK guide](docs/manual/application/Projects.md#universal-windows-sdk)
for Debug and prebuilt dependencies.

To build both Windows SDK architectures for separate installation, run
`./tools/build-windows.cmd Release` or `./tools/build-windows.cmd Debug`.
The script selects the compiler for each preset, enables LBX (requires the
sibling checkout), disables tests and leaves installation to the separate
commands below. Release is the default.

For individual architectures, use the matching Native Tools shell.

```powershell
# In the x86 Native Tools PowerShell/Command Prompt:
cmake --preset windows-x86-release -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF
cmake --build --preset windows-x86-release
cmake --install build/windows-x86-release --prefix "$HOME/SDKs/Ladybyte-x86"
# In the x64 Native Tools shell:
cmake --preset windows-x64-release -DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF
cmake --build --preset windows-x64-release
cmake --install build/windows-x64-release --prefix "$HOME/SDKs/Ladybyte-x64"
```

Debug presets use a separate debug dependency build. Automatic provisioning
is for single-configuration Ninja builds. A matching existing stack can be
supplied with `-DLADYBYTE_WINDOWS_DEPS_ROOT=C:/sdk/gtk` (legacy
`LADYBYTE_PANGO_ROOT` is an alias); use `LADYBYTE_WINDOWS_DEPS_AUTO=OFF`
to prohibit automatic builds. Set `LADYBYTE_WINDOWS_DEPS_BUILD_DIR=C:/lbdeps`
for a short reusable build path or `LADYBYTE_GVSBUILD_MSYS_DIR` to use an
existing MSYS2 installation. Configure with a matching MSVC target; CMake
link-checks the architecture-specific dependency libraries.

The Windows SDK includes the matching text/localization dependency headers,
import libraries, DLLs and notices. Use `ladybyte_copy_runtime_dlls(my_app)`
for ordinary CMake executables; generated applications already stage these
DLLs during build/package. Do not mix x86 and x64 prefixes in CMAKE_PREFIX_PATH.

See the [desktop example](modules/application/examples/desktop.cc).

## Testing

Run `python tools/test_management.py` for CLI editing tests. Run
`python tools/test_sdk.py build/sdk` on a Release build with LBX to
exercise installation, relocation, plain consumers and generated apps.
Add `--l10n` with localization and host tools built, and `--web` with
an activated Emscripten SDK.


When included via `add_subdirectory` or FetchContent, Ladybyte skips its
tests and leaves the parent project's `BUILD_TESTING` setting unchanged.
Standalone builds enable tests by default. With `BUILD_TESTING=ON`, CMake looks for
Catch2 3 and fetches v3.8.1 from GitHub if missing. Set `BUILD_TESTING=OFF`
to skip Catch2 and all tests.

```sh
cmake -S . -B build-tests -DBUILD_TESTING=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Module tests link privately to `Catch2::Catch2WithMain` and register cases
with `catch_discover_tests`. The platform and graphics tests use SDL3's dummy
video driver and can run without a display.

## Documentation

The [documentation guide](docs/README.md) covers the Reference Manual, Cookbook,
generated C++ API Reference, local preview and GitHub Pages deployment.

```sh
npm ci --prefix docs
cmake -S docs -B build-docs
cmake --build build-docs --target docs
npm run preview --prefix docs
```
