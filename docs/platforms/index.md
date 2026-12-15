# Native window platforms

Include `<ladybyte/app/window.h>` and link `ladybyte::platform` or `ladybyte::ladybyte`.
Use the [desktop example](../tutorials/index.md) on Windows, macOS and Linux.
All window calls, including destruction, belong on the main thread.
The library creates a blank surface. Use [Application](../modules/events.md) for input and event routing. Rendering remains separate.

## Windows and macOS

Windows uses the wide Win32 API with User32 and Imm32. macOS uses Objective-C++ with
ARC and the system AppKit and Foundation libraries. CMake links the native
dependencies. Dimensions request an initial client area in Win32 window units
or macOS points. The desktop event pump services the calling thread.

## Linux

For both backends on Debian or Ubuntu, install the development packages.

```sh
sudo apt install pkg-config libx11-dev libxi-dev libxkbcommon-dev libwayland-dev wayland-protocols
```

Wayland requires a C compiler and `wayland-scanner` for stable xdg-shell
bindings. The client maps its first frame with a shared memory buffer.
There are no client-side title bars. Use the compositor's close shortcut
if it supplies no decorations. X11 uses Xlib and the window manager's
delete protocol.

Automatic selection tries Wayland first, then X11. To require a backend
at runtime set `config.backend` to `WindowBackend::Wayland` or
`WindowBackend::X11`. To build just one, disable the other with
`-DLADYBYTE_X11=OFF` or `-DLADYBYTE_WAYLAND=OFF`. At least one development
package must be detected when windowing is enabled.

## Android

Use the Android NDK CMake toolchain. The activity creates and owns the
surface. In `ANativeActivityCallbacks::onNativeWindowCreated`, pass the
callback's `ANativeWindow*` as `config.host` and call `window.open(config)`.
LadyByte acquires one reference. Keep the Window in activity state and call
`window.close()` in `onNativeWindowDestroyed` before returning. Reopen on
the next creation callback. Polling dimensions cannot replace these callbacks.

## iOS

Target iOS 13 or the oldest deployment target supported by your Xcode SDK,
whichever is newer. On targets earlier than iOS 16.3, use
`Logger::log(level, text)` for preformatted messages. The standard library's
formatting functions can require newer floating-point conversions even for
integer arguments.

From an Objective-C++ scene delegate,
pass `(__bridge void*)windowScene` as `config.host` when connecting a
`UIWindowScene`. LadyByte creates a UIWindow with an empty root controller.
Retain the C++ Window for the scene lifetime and close it when disconnecting.
Both mobile platforms use host sizing and ignore the requested title.

## Web with Emscripten

Configure with `emcmake cmake -S . -B build/web -DBUILD_TESTING=OFF`.
Supply an existing HTML canvas matching `config.canvas` (default `#canvas`).
Opening sets the document title and canvas backing dimensions. Closing leaves
the host element in the DOM. Keep the Window alive between browser animation
frames and call `poll()` from a frame callback. A blocking loop prevents
browser events.

Mobile and browser applications supply their own entry points, packaging
and event loops. The repository builds libraries for these hosts.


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
and restricts pkg-config to that installation. To reproduce the dependency selection, use
`x64-windows`, `arm64-osx-dynamic`, or `x64-linux-dynamic` with that registry
and install `pango`, `cairo[fontconfig,freetype]`, `harfbuzz`, `fontconfig`,
and `pkgconf`. Set `PKG_CONFIG_LIBDIR` to the triplet's `lib/pkgconfig` and
`share/pkgconfig` directories, clear `PKG_CONFIG_PATH`, and pass
`-DPKG_CONFIG_EXECUTABLE=<path-to-pkgconf>` to CMake. On Windows, add the
triplet's `bin` directory to `PATH` for the DLLs.

For a hosted build, point `PKG_CONFIG_LIBDIR` at target-only package metadata
and set `PKG_CONFIG_SYSROOT_DIR` if those files use sysroot-relative prefixes.
A compatible `LADYBYTE_UI_FETCH` triplet is another way to supply the target
libraries. The hosted CI configurations currently ship neither those packages
nor a maintained dependency recipe. Follow
[issue #8](https://github.com/noon-in-jar/ladybyte/issues/8) for the hosted gaps.
