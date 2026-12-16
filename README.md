![LadyByte — Tiny bug. Big worlds.](branding/banner.svg)

# LadyByte

[Ladybook — The official LadyByte documentation](docs/index.md) · [Build locally](docs/README.md)

LadyByte is a collection of C++23 static libraries. Core exposes the build
version, Platform provides native windows and optional UI provides CPU drawing and widgets. Link a module
individually or use `ladybyte::ladybyte` to link all enabled modules.

| Module | CMake target | Archive on macOS and Linux |
| --- | --- | --- |
| <img src="branding/modules/core.svg" width="32" alt=""> Core | `ladybyte::core` | `libladybyte-core.a` |
| <img src="branding/modules/platform.svg" width="32" alt=""> [Platform](docs/modules/platform/index.md) | `ladybyte::platform` | `libladybyte-platform.a` |
| <img src="branding/modules/app.svg" width="32" alt=""> [App](docs/modules/app/index.md) | `ladybyte::app` | `libladybyte-app.a` |
| <img src="branding/modules/math.svg" width="32" alt=""> Math | `ladybyte::math` | `libladybyte-math.a` (default) |
| <img src="branding/modules/graphics.svg" width="32" alt=""> Graphics | `ladybyte::graphics` | `libladybyte-graphics.a` |
| <img src="branding/modules/image.svg" width="32" alt=""> Image | `ladybyte::image` | `libladybyte-image.a` |
| <img src="branding/modules/text.svg" width="32" alt=""> Text | `ladybyte::text` | `libladybyte-text.a` |
| <img src="branding/modules/canvas.svg" width="32" alt=""> Canvas | `ladybyte::canvas` | `libladybyte-canvas.a` |
| <img src="branding/modules/ui.svg" width="32" alt=""> UI | `ladybyte::ui` | `libladybyte-ui.a` |

In future API documentation, the [module icons](branding/modules/) beside
each function will show which modules it uses.

Include `<ladybyte.h>` for all modules or a single header such as
`<ladybyte/core.h>`. Call `ladybyte::core::version()` to read the version
of the linked Core library.

## Repository layout

Each active module owns its headers, sources and CMake target under
`modules/`. The umbrella header is `modules/include/ladybyte.h`.
Native implementations live under `modules/platform/src/`. Tests live in
`tests/`. Directories containing only `.gitkeep` reserve space for future work.

## Shared graphics data

Include `<ladybyte/graphics.h>` and link `ladybyte::graphics` for colors,
geometry, pixel formats and borrowed pixel buffers. Graphics uses the C++
standard library. Image, Platform, Text and UI share its types.
Applications that also link `ladybyte::math` can include
`<ladybyte/graphics/math.h>` for vector and matrix conversions.

With the installed package:

```cmake
find_package(ladybyte CONFIG REQUIRED COMPONENTS graphics)
target_link_libraries(my_target PRIVATE ladybyte::graphics)
```

See the [Graphics guide](docs/modules/graphics.md) for pixel layouts and
window frame compatibility.

## Standalone typography

Enable `LADYBYTE_TEXT` and link `ladybyte::text` to shape and measure UTF-8
with `<ladybyte/text.h>`. UI enables Text automatically. See the
[module guide](docs/modules/index.md) for dependencies and a usage example.

```sh
cmake -S . -B build/text -DLADYBYTE_TEXT=ON -DLADYBYTE_WINDOWING=OFF -DBUILD_TESTING=OFF
cmake --build build/text --target ladybyte-text
```

## Build and test

Use `cmake --preset debug`, `cmake --build --preset debug` and
`ctest --preset debug` to build and test in `build/debug`.
The `release` configure and build presets omit tests by default.

Use CMake 3.24 or newer and a C++23 compiler. On Linux install X11 or
Wayland development files (see [platforms](docs/platforms/index.md)).
Disable windowing with `-DLADYBYTE_WINDOWING=OFF` for headless builds.
Enable `-DLADYBYTE_WINDOW_EXAMPLE=ON` to build the [desktop example](examples/hello-window/main.cpp).

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

CMake looks for Catch2 3 locally, then uses Git to fetch v3.8.1 if needed.
Pass `-DBUILD_TESTING=OFF` at configure time to build only the libraries.

## Version

CMake prints the version during configuration and refreshes
`build/version.txt` on each build. A clean checkout of tag `0.1.0` yields
`0.1.0`. Later commits yield `0.1.0-main` on the main branch or
`0.1.0-a1b2c3d` with a detached HEAD. Before the first release tag,
the base version is `0.0.0`.

Staged or unstaged changes to tracked files append `+dirty`.
Untracked files are ignored.

## License

[MIT](LICENSE) © 2026 Noon in Jar
