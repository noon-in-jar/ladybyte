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
