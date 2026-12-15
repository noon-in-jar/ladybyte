# Native window platforms

See [Platform backend setup](../modules/platform/backends/index.md) and
[compatibility](../modules/platform/compatibility.md) for native application
infrastructure. Backend-specific entry points remain available here for
existing links.

## Windows and macOS

[Win32](../modules/platform/backends/windows.md) · [Cocoa](../modules/platform/backends/macos.md)

## Linux

[X11](../modules/platform/backends/x11.md) · [Wayland](../modules/platform/backends/wayland.md)

## Android

[NativeActivity and native surfaces](../modules/platform/backends/android.md)

## iOS

[UIKit and scene integration](../modules/platform/backends/ios.md)

## Web with Emscripten

[Browser and canvas integration](../modules/platform/backends/web.md)

## Text and UI coverage

The [Text and UI workflow](https://github.com/noon-in-jar/ladybyte/actions/workflows/typography.yml)
builds two desktop profiles. The first enables standalone Text with native
windowing disabled. The second enables Text and UI, including Canvas and
Image, and runs the full test suite and a headless `hello-ui` smoke test.
The CPU drawing path uses Cairo and has no GPU dependency. The
[native window workflow](https://github.com/noon-in-jar/ladybyte/actions/workflows/window.yml)
continues to check Platform independently of Text and UI.

| Target | Text and UI build coverage | Runtime coverage in CI |
| --- | --- | --- |
| Windows x64 | Standalone Text and full UI | Headless tests and example smoke |
| macOS arm64 | Standalone Text and full UI | Headless tests and example smoke |
| Linux x64 | Standalone Text and full UI with X11 and Wayland | Headless tests, X11 presentation under Xvfb, and Wayland presentation under headless Weston |
| Android arm64, API 26 | Window cross-build and Text/UI configure probe. Target PangoCairo, PangoFT2, Cairo with FreeType, HarfBuzz, and Fontconfig packages are unprovisioned. | No emulator run |
| iOS Simulator | Window cross-build and Text/UI configure probe. The simulator ABI needs its own typography libraries and pkg-config metadata. | No simulator run |
| Web, Emscripten 4.0.10 | Window display-check cross-build and Text/UI configure probe. The typography stack needs WebAssembly builds, including Fontconfig and FreeType-backed Cairo. | No browser run |

Headless tests cover Latin and Arabic shaping with bundled fonts, Canvas
compositing, PNG/JPEG loading, widget layout, pointer and keyboard routing,
DPI changes, and surface loss and recovery. Windows and macOS native UI
presentation is outside automated runtime coverage. The hosted jobs visibly
report the expected missing target dependency set in their summaries. When a
target dependency set is provisioned, the same jobs compile Text and UI.
Other configure errors and build failures fail the job.

Desktop CI uses shared libraries from the [vcpkg 2025.06.13 registry](https://github.com/microsoft/vcpkg/releases/tag/2025.06.13)
and caches compiled packages by runner image and triplet. It verifies the
typography dependencies with pkg-config restricted to the vcpkg installation.
To reproduce the dependency selection, use
`x64-windows`, `arm64-osx-dynamic`, or `x64-linux-dynamic` with that registry
and install `pango`, `cairo[fontconfig,freetype]`, `harfbuzz`, `fontconfig`,
and `pkgconf`. Set `PKG_CONFIG_LIBDIR` to the triplet's `lib/pkgconfig` and
`share/pkgconfig` directories, clear `PKG_CONFIG_PATH`, and pass
`-DPKG_CONFIG_EXECUTABLE=<path-to-pkgconf>` to CMake. On Windows, add the
triplet's `bin` directory to `PATH` for the DLLs. For the Linux UI build,
append the system search path from `pkg-config --variable=pc_path pkg-config`
to `PKG_CONFIG_LIBDIR` so CMake can also find the native display packages.

For a hosted build, point `PKG_CONFIG_LIBDIR` at target-only package metadata
and set `PKG_CONFIG_SYSROOT_DIR` if those files use sysroot-relative prefixes.
A compatible `LADYBYTE_UI_FETCH` triplet is another way to supply the target
libraries. The hosted CI configurations currently ship neither those packages
nor a maintained dependency recipe. Follow
[issue #8](https://github.com/noon-in-jar/ladybyte/issues/8) for the hosted gaps.

## Open a window using the desktop default

```{literalinclude} ../../examples/platform/hello-window.cpp
:language: cpp
```
