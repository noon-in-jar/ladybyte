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

On Windows, use the [x64 Native Tools shell and a fresh Ninja build directory](docs/manual/application/Projects.md#install-the-sdk).
The automatic SDK requires an x64 target. A 64-bit Windows host can still
default to a 32-bit compiler.

Pass these options to CMake for offline Pango builds. Explicit
paths take precedence over pkg-config and system discovery.

- For prebuilts, use `-DLADYBYTE_PANGO_ROOT=C:/sdk/gtk`. The prefix must
  contain the matching stack's headers, libraries and DLLs in `include`,
  `lib` and `bin`. The existing `FETCHCONTENT_SOURCE_DIR_LADYBYTE_GVSBUILD`
  override also works.
- To compile local sources, add `-DLADYBYTE_PANGO_SOURCE_DIR=C:/src/pango-1.56.4`.
  The SDK supplies the supporting libraries and pkg-config. You can omit
  the SDK if Meson and CMake already find the dependencies locally.
  Meson downloads are disabled. Reconfigure after editing Pango sources.

When Pango is missing on native MSVC x64, FetchContent downloads the
checksum-pinned [Gvsbuild 2026.12.0 SDK](https://github.com/wingtk/gvsbuild/releases/tag/2026.12.0)
(about 306 MB) for dependencies and Pango 1.56.4 sources. Both fetched
and local source builds run at configure time and require Meson, Ninja
and Python on PATH. Use an x64 developer shell for MSVC.

For native MSVC builds, call `ladybyte_copy_runtime_dlls(my_app)` after
adding Ladybyte and defining the executable. After linking, this copies
the required Gvsbuild and fetched ICU DLLs beside the executable.
Alternatively, add the SDK's `bin` directory to the application's runtime
`PATH`. For source builds put the generated Pango install prefix's `bin`
directory before the SDK so the loader finds the newly built DLLs first.
Other targets need the development files installed locally.

With internationalization or localization enabled, Windows x64 MSVC
builds also fetch ICU4C 78.1 if ICU 73+ is missing or incomplete.
If using `PATH`, add the printed ICU `bin64` directory as well.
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
