# macOS / Cocoa

Configure native windowing on with an Apple toolchain that supports
Objective-C++23 and ARC. CMake links AppKit, Foundation, CoreGraphics and
QuartzCore. Select Cocoa or Automatic. AppKit operations run on the main
thread. The adapter uses `NSApplication` without taking over host menu or
delegate policy. Pump with the desktop loop and let the native wait bridge
service the run loop.

Multiple windows, focus, close veto, move, resize and native style actions
use AppKit. Fullscreen uses the native toggle and is asynchronous. Logical
client dimensions are points and backing dimensions are pixels. Re-query
after changing displays. The adapter translates keyboard and mouse input,
committed text, marked text and application activation. It presents using
a CoreGraphics image hosted by the view’s layer.

```cpp
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Cocoa};
```

Use this config in [the desktop program](../examples/hello-window.md).
Run from a graphical session. Use `ladybyte-events-check` with
`LADYBYTE_WINDOW_EXAMPLE=ON` to exercise view callbacks and two windows.
