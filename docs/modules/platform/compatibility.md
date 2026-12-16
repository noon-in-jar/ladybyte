# Platform compatibility

Statuses describe implementation in this checkout. **Supported** indicates a
working adapter path in source. **Partially supported** indicates a subset or
an implementation restriction. **Unsupported** indicates the feature has no
path on that backend. **Host-dependent** requires optional APIs, permissions
or host support. **Declared only** means the public event or property exists
without a native producer in the listed configuration. **Unverified**
describes runtime evidence in the testing table.

:::{container} platform-compatibility
| Feature | Win32 | Cocoa | X11 | Wayland | Android | UIKit | Web | Headless |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Window creation | Supported | Supported | Supported | Supported | Host-dependent | Host-dependent | Host-dependent | Supported |
| Multiple windows | Supported | Supported | Supported | Supported | Host-dependent | Host-dependent | Host-dependent | Supported |
| Move observation | Supported | Supported | Supported | Unsupported | Unsupported | Unsupported | Unsupported | Synthetic |
| Logical resize observation | Supported | Supported | Supported | Declared only | Host-dependent | Host-dependent | Supported | Synthetic |
| Focus events | Supported | Supported | Supported | Host-dependent | Host-dependent | Supported | Supported | Synthetic |
| Show and hide commands | Supported | Supported | Host-dependent | Unsupported | Unsupported | Supported | Unsupported | Unsupported |
| Resizability command | Supported | Supported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported |
| Always-on-top command | Supported | Supported | Host-dependent | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported |
| Transparency command | Unsupported | Supported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported |
| Activation command | Host-dependent | Supported | Host-dependent | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported |
| Minimize | Supported | Supported | Host-dependent | Partially supported | Unsupported | Unsupported | Unsupported | Unsupported |
| Maximize | Supported | Supported | Host-dependent | Host-dependent | Unsupported | Unsupported | Unsupported | Unsupported |
| Fullscreen | Supported | Supported | Host-dependent | Host-dependent | Unsupported | Unsupported | Host-dependent | Unsupported |
| Decoration control | Supported | Supported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported |
| Occlusion state | Declared only | Supported | Supported | Declared only | Declared only | Declared only | Declared only | Synthetic |
| Keyboard | Supported | Supported | Supported | Host-dependent | Host-dependent | Host-dependent | Supported | Synthetic |
| Mouse | Supported | Supported | Supported | Host-dependent | Unsupported | Unsupported | Supported | Synthetic |
| Raw mouse counts | Supported | Unsupported | Unsupported | Unsupported | Unsupported | Unsupported | Partially supported | Synthetic |
| Touch | Unsupported | Unsupported | Host-dependent | Host-dependent | Host-dependent | Supported | Supported | Synthetic |
| Gamepad polling | Declared only | Declared only | Declared only | Declared only | Declared only | Declared only | Declared only | Synthetic |
| Text commits | Supported | Supported | Host-dependent | Host-dependent | Unsupported | Supported | Host-dependent | Synthetic |
| IME composition | Supported | Supported | Unsupported | Host-dependent | Unsupported | Unsupported | Supported | Synthetic |
| Display scaling | Host-dependent | Supported | Unsupported | Partially supported | Host-dependent | Supported | Supported | Synthetic |
| Connected display enumeration | Supported | Supported | Partially supported | Partially supported | Unsupported | Partially supported | Unsupported | Supported (empty) |
| Window-independent display hotplug events | Supported | Observer-dependent | RandR-dependent | Supported with a live Wayland registry | Unsupported | Observer-dependent | Unsupported | Unsupported |
| Close cancellation | Supported | Supported | Supported | Supported | Unsupported | Unsupported | Unsupported | Supported |
| Blocking event waits | Supported | Supported | Supported | Supported | Unsupported | Unsupported | Unsupported | Supported |
| Hosted execution | Unsupported | Unsupported | Unsupported | Unsupported | Host-dependent | Supported | Supported | Unsupported |
| Software presentation | Supported | Supported | Host-dependent | Partially supported | Host-dependent | Supported | Host-dependent | Supported |
| Surface recovery in same window | Unsupported | Unsupported | Unsupported | Unsupported | Host-dependent | Unsupported | Unsupported | Synthetic |
| Explicit Headless selection in host build | Supported | Supported | Supported | Supported | Supported | Supported | Supported | Supported |
:::

In a headless-only build, enumeration succeeds with an empty list. A native
build whose display connection is unavailable reports `Unsupported`; a connected
native backend whose current topology cannot be collected reports `Failed` and
keeps the last successful registry. Linux prefers Wayland when it has a valid
snapshot, falls back to X11 otherwise, and retires public IDs when authority
changes. Native runtime support remains dependent on the host protocol and is
not implied by the compile-time compatibility table.

Win32 fullscreen uses a borderless toggle. Browser relative movement requires
pointer lock and browser policy. X11 resizing and actions depend partly on
the window manager. Wayland presentation uses a finite number of buffers
and checks scaled dimensions. Host-dependent Android features distinguish
the exclusive NativeActivity integration from a borrowed native window.
Synthetic cells describe App routing and snapshots; they have
no native producer on Headless.

## Testing coverage

This table describes the repository’s tests and CI configuration. See the
[native window workflow](https://github.com/noon-in-jar/ladybyte/actions/workflows/window.yml)
for executed job results. Catch2 integration tests exercise Platform and App using
in-memory windows. Native runtime smoke tests exercise an actual display
protocol and a subset of the adapter.

| Backend | Compile coverage | Unit and integration coverage | Native runtime coverage |
| --- | --- | --- | --- |
| Win32 | Compiled in CI | Shared Platform tests | Unverified by the native workflow. The display smoke executable is compiled. |
| Cocoa | Compiled in CI | Shared Platform tests | Desktop smoke manually verified for open, present, poll and close. CI compiles the separate event harness. |
| X11 | Compiled in CI | Shared Platform tests | Native runtime tested in CI with Xvfb for open, present, poll and close. |
| Wayland | Compiled in CI | Shared Platform tests | Native runtime tested in CI with Weston for open, present, poll and close. |
| Android | Cross-compiled only | Shared logic tested through Headless | Unverified by this workflow. |
| UIKit | Cross-compiled only | Shared logic tested through Headless | Unverified by this workflow. |
| Web | Cross-compiled only | Shared logic tested through Headless | Unverified by this workflow. |
| Headless | Compiled in CI | Unit tested and integration tested via Platform and App suites | In-memory CTest coverage for routing, input recovery, lifecycle, waits and presentation. |

The local Cocoa event harness returned exit code 4 at its resize and
window-state assertion, both with this documentation change and on the
unmodified branch. That run supplies no passing evidence for the remaining
assertions in the harness.

Feature-specific instructions are under [Native backends](backends/index.md).

## Detect a capability at runtime

Check the live backend before offering an optional native action.

```cpp
const auto backend = app.backend(id);
if (backend == ladybyte::app::WindowBackend::Headless)
    std::cout << "Using an in-memory framebuffer\n";
if (app.features(id).closeCancellation)
    std::cout << "Close requests can be vetoed\n";
```

## Platform Context capability coverage

The table lists the native paths reported as `Supported` or `Partial` by
[Context capability queries](api/capabilities.md). A listed path can still
depend on the installed adapter, host configuration, or runtime protocol.

| Backend | Reported capabilities |
| --- | --- |
| Win32 | Multiple windows, move and resize observation, native decorations, minimize, maximize, fullscreen, always on top, HiDPI, hover, pointer capture, optional raw mouse input, physical keyboard, keyboard layout notifications, text input and composition, application activation. |
| Cocoa | Multiple windows, move and resize observation, native decorations, transparency, minimize, maximize, fullscreen, always on top, HiDPI, hover, physical keyboard, text input and composition, application activation. |
| X11 | Multiple windows, move and resize observation, minimize, hover, physical keyboard and keyboard layout notifications. EWMH gates maximize, fullscreen and always on top. XIM gates text input. XI 2.2 gates touch and multitouch. |
| Wayland | Multiple windows, minimize, maximize, fullscreen, output hotplug and protocol-dependent HiDPI. A seat enables the keyboard, layout notification, text, touch, multitouch and hover paths. The optional text-input protocol enables composition. |
| Android | NativeActivity resize observation, HiDPI, physical keyboard, soft keyboard and its visibility requests, touch and multitouch, foreground and background, suspension and resumption, memory pressure. |
| UIKit | Hosted multiple windows, resize observation, HiDPI, physical keyboard, soft keyboard and its visibility requests, text input, touch and multitouch, application activation, foreground and background, suspension and resumption, memory pressure. |
| Web | Hosted multiple canvases and resize observation, HiDPI, fullscreen, hover, pointer capture, pointer lock and relative mouse input, physical keyboard, soft keyboard and its visibility requests, text input and composition, touch and multitouch, document visibility and the lifecycle events derived from it. |
| Headless | No native platform capabilities. |
