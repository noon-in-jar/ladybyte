# Platform context

Use `ladybyte::platform::ContextManager` from `<ladybyte/platform.h>` on the main
thread, including initialization, shutdown, and destruction.

`initialize()` defaults to SDL3 and returns a result with an owned error message
on failure. A second initialization returns `AlreadyInitialized` and leaves the
current context intact. After `shutdown()`, initialization can be retried.

`getContext()` returns a borrowed pointer or null before initialization and
after shutdown. The pointer expires when the manager shuts down or is destroyed.

Each initialized manager holds one [SDL video subsystem reference](https://wiki.libsdl.org/SDL3/SDL_Init).
Shutdown and destruction release that reference. The manager leaves process-wide
`SDL_Quit()` to the application after all SDL users have finished.

## Clipboard

Use `ladybyte::platform::clipboard` from `<ladybyte/platform.h>` on the main
thread while a context is initialized. All windows share the system clipboard.
Each write replaces the existing contents with one representation.

```cpp
namespace clip = ladybyte::platform::clipboard;

bool copyPng(clip::Bytes png) {
    return clip::writeData("image/png", std::move(png)).has_value();
}

void paste() {
    if (auto png = clip::readData("image/png")) {
        // Decode the owned bytes in *png before rendering.
    }
}
```

- `writeText("Hello")` and `readText()` exchange UTF-8. Embedded NULs are
  rejected. Writing empty text clears the clipboard. The application window
  host uses these functions for text input copy, cut and paste.
- `writeData("application/x-example", {0, 255})` and
  `readData("application/x-example")` exchange nonempty byte vectors.
  Supply the same MIME type on both sides. Images use encoded bytes such as
  PNG. Ladybyte performs no validation or transcoding of the payload.
- Writes return `core::Result<void, Error>`. Reads return a result containing
  an owned `std::string` or `clipboard::Bytes`. Missing or empty content,
  invalid arguments and backend failures return `ClipboardOperationFailed`.

[SDL may request bytes later](https://wiki.libsdl.org/SDL3/SDL_SetClipboardData).
The backend retains its own offer. Keep processing events while serving other
applications. Available formats and persistence after exit depend on the
video driver and clipboard manager. See `ClipboardUpdateEvent` for changes.

## Windows

Create and use windows on the main thread. A successful `createWindow()`
returns an ID for use with the owning context. `getWindow()` returns a borrowed
pointer or null for an unknown ID. Destroying a window also destroys its
descendants. Their IDs and pointers expire immediately. Context shutdown
releases all remaining windows before releasing SDL video.

Dimensions must be positive. Modal windows and popups require a live parent
in the same context. Popups use SDL's interactive popup menu role and cannot
be modal. Native support varies by video driver. If SDL rejects a request,
creation returns `WindowCreationFailed` with the SDL error message.

`isVisible()` reports whether SDL marks the window as hidden. It does not
test whether another window obscures it.

### Desktop decorations

Use these APIs on the main thread. The existing `WindowDescriptor::decorated`
selects Native or Frameless at creation. Check `supports()` on the live window
and inspect each operation's result. A capability describes a family of requests.
Individual controls can be absent, and a compositor can decline a request.
Unsupported queries and setters return `ErrorCode::UnsupportedOperation`.
Popups, dummy video, mobile and web drivers expose no decoration capabilities.

```cpp
using namespace ladybyte::platform;

auto configure(Window& window) -> ladybyte::core::Result<void, Error> {
    auto result = window.setDecoration(WindowDecoration::Frameless);
    if (!result) return result;
    return window.setHitTestCallback([](Point p) {
        if (p.y < 6) return WindowHitTest::ResizeTop;
        if (p.y < 32) return WindowHitTest::Caption;
        return WindowHitTest::Client;
    });
}
```

The window owns the callable until replacement, clearing with `{}`, or
destruction. Keep captured references alive. SDL may call it synchronously
outside polling. Only classify the point. Do not mutate or destroy the window
or throw from it. SDL accepts client, drag and eight resize regions. Exceptions
and the reserved button/menu values fall back to client input.
`NativeButtonHitTesting` is false. Handle custom buttons as ordinary client
controls. See [SDL hit testing](https://wiki.libsdl.org/SDL3/SDL_SetWindowHitTest).

| Capability | Windows | macOS | Linux |
| --- | --- | --- | --- |
| Native, Frameless, SDL hit testing | Yes | Yes | X11 and Wayland |
| Extended client area | No | Full-size content view | No |
| Style | DWM caption, text and border RGB when available | Title visibility and transparent title bar | No |
| Standard controls | Read state and bounds | Read bounds, hide, disable or enable | No |
| Explicit system move and resize | Posted window commands | No | No |
| System menu request | SDL | No | Wayland |

Title and button bounds use window units relative to the upper-left client
corner. Native title bars can have negative Y. Frameless title bounds are
empty. Linux uses the top frame inset including any border when reported,
otherwise the native geometry is unavailable. Style queries return the last
accepted configuration. A style with unsupported fields is rejected as a unit.
Custom height, icon visibility, forced appearance and native button positioning
are unavailable. AppKit's green button maps to Maximize. No backend has an
independent Fullscreen control. Hiding a button never changes close handling,
resizability or keyboard shortcuts.

For Wayland, return caption or resize regions from the callback so SDL can
use the original input serial. SDL's public window API does not expose the
seat and serial for separate move/resize calls. Request the system menu
during user input. Acceptance does not guarantee the compositor displays it.
See [xdg-shell](https://wayland.app/protocols/xdg-shell),
[AppKit standard buttons](https://developer.apple.com/documentation/appkit/nswindow/standardwindowbutton(_:))
and [DWM attributes](https://learn.microsoft.com/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute).

`pollEvents()` delivers queued decoration, title and button changes after
draining SDL, before deferred closure. These events have native type zero.
Frame inset changes compare available SDL measurements between polls.
A system theme broadcast also produces a targeted `WindowThemeChangedEvent`
for each window. Existing close request semantics are unchanged.

## Using events

Link your application to `ladybyte::platform` or `ladybyte::ladybyte` and
include `<ladybyte/platform.h>`. Choose the dispatcher based on which events
you want to receive.

| Subscribe on | Use it for |
| --- | --- |
| `context.getEventDispatcher()` | Application quit and events across the context's windows |
| `window->getEventDispatcher()` | Input and window changes for that window, plus broadcasts such as quit |

Call `context.pollEvents()` once per frame on the main thread. SDL has one
queue, so polling any context delivers events to all participating contexts.
Use this in place of your own [SDL polling loop](https://wiki.libsdl.org/SDL3/SDL_PollEvent).

### Example application

This example prints horizontal and vertical scroll amounts. Press Q or use
the native close button to close the window. An application quit request
also ends the loop.

```cpp
#include <ladybyte/platform.h>

#include <chrono>
#include <iostream>
#include <thread>

int main() {
  using namespace ladybyte::platform;

  ContextManager manager;
  if (auto result = manager.initialize(); !result) {
    std::cerr << result.error().message << '\n';
    return 1;
  }

  auto& context = *manager.getContext();
  auto id = context.createWindow({});
  if (!id) {
    std::cerr << id.error().message << '\n';
    return 1;
  }

  auto* window = context.getWindow(*id);
  auto& events = window->getEventDispatcher();
  bool running = true;

  auto quit = context.getEventDispatcher().subscribe<QuitEvent>(
    [&](const QuitEvent&) { running = false; });

  auto key = events.subscribe<KeyPressEvent>(
    [window](const KeyPressEvent& event) {
      if (!event.repeat && event.codePoint == U'q') {
        window->requestClose();
      }
    });

  auto wheel = events.subscribe<MouseWheelEvent>(
    [](const MouseWheelEvent& event) {
      std::cout << event.deltaX << ", " << event.deltaY << '\n';
    });

  while (running) {
    context.pollEvents();
    if (!running || !context.getWindow(*id)) {
      break;
    }
    // A real application can update and draw here.
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
  }
}
```

**Keep each connection alive.** Discarding the return value of `subscribe()`
immediately disconnects that listener. Call `wheel.disconnect()` to stop
receiving wheel events early. Destroying a window disconnects its listeners.
After polling, look up the window by ID before using it again.

### Using a listener object

For a stateful handler, implement `ladybyte::core::EventListener`. Insert
this example before the loop above. The subscription filters by event type
before calling `onEvent()`, which receives a base reference.

```cpp
struct ResizeListener final : ladybyte::core::EventListener {
  void onEvent(const ladybyte::core::Event& event) override {
    if (const auto* size = dynamic_cast<const WindowResizedEvent*>(&event)) {
      std::cout << size->width << " x " << size->height << '\n';
    }
  }
};

ResizeListener listener;
auto resize = events.subscribe<WindowResizedEvent>(listener);
```

Declare the listener before its connection so the connection is destroyed
first. Copy any event data you need after the callback returns. See the
[core event guide](../core/README.md) for subscription and lifetime rules.

### Event routing and payloads

- A targeted event goes first to the owning context and then to its window.
  The window's parent and siblings do not receive it. Events without a target,
  including `QuitEvent`, go to each context and its windows. Quit is a
  notification. The application decides when to exit.
- SDL reports `WindowDestroyedEvent` after removal. All contexts receive that
  notification with the old ID. Other events for absent windows are ignored.
- Delivery is synchronous. Nested polling returns immediately. Contexts created
  during a pass participate starting with the next pass. Shutdown detaches the
  manager immediately, but the current pass retains its contexts until it ends.
  Disconnect listeners before releasing their application state.
- Subscribe to `PlatformEvent` for all events, or to a family such as
  `KeyEvent`, `MouseEvent`, `WindowEvent`, `FingerEvent`, or `DeviceEvent`.
  [events.h](include/ladybyte/platform/events.h) lists the concrete types.
  Every event exposes `timestampNs`, `windowId` (zero for no target), and
  `nativeType`. Numeric codes, masks and device IDs use SDL3 values.
- `KeyPressEvent` and `KeyReleaseEvent` carry the layout key code, physical
  scan code, raw code, modifiers, repeat flag and optional Unicode code point.
  For typed text, call `window->startTextInput()` and check its result.
  `TextInputEvent::text` contains committed UTF-8. Editing and candidate
  events carry IME composition data. Call `stopTextInput()` when done.
  See [SDL text input](https://wiki.libsdl.org/SDL3/SDL_StartTextInput).
- `MouseWheelEvent::deltaX` and `deltaY` retain fractional scroll amounts
  and SDL's direction. If `flipped` is true, negate both values to undo the
  direction reversal. Whole ticks are optional starting in SDL 3.2.12.
- Text, candidate lists, file drops and clipboard MIME types are copied.
  `UserEvent::data1` and `data2` remain borrowed, with ownership defined
  by the sender. Unrecognized event types produce `UnknownEvent`.
- Polling translates events SDL delivers. The context initializes video.
  Device events requiring other subsystems, opened devices or permissions
  depend on the application enabling them. Platform lifecycle notifications
  available only through native callbacks cannot be recovered by polling.
  Pinch, screen keyboard and display usable-bounds events require SDL 3.4
  headers. Newer pen metadata is optional.

## Closing windows

`pollEvents()` delivers native `WindowCloseRequestedEvent` notifications and
then closes requested windows after draining the queue. `requestClose()`
schedules removal without generating a native event. Closing a parent releases
all descendants before the parent. Closing a child preserves its parent and
siblings. `destroyWindow(id)` is immediate outside polling and deferred during
callbacks.

For applications that drain SDL directly, `processWindowCloseRequests()`
remains a separate close-only path. Call it for each context before consuming
other events. It leaves unrelated events in the SDL queue.

## Window tests

With `BUILD_TESTING=ON`, run the automated platform suite from the repository root
(replace `build` with your configured build directory).

```sh
cmake --build build --target ladybyte-platform-tests
ctest --test-dir build -R '^platform\.' --output-on-failure
```

These tests use SDL's dummy driver. To check native window behavior on a desktop,
run the separate visual target with the default video driver.

```sh
cmake --build build --target check-window-visual
```

Watch for these changes over about twelve seconds.

1. A blue 480 × 320 window turns green and grows to 760 × 360. Its title
   changes to match the color and size.
2. A borderless amber rectangle appears, disappears for one second, and returns.
   It closes automatically.
3. Close the window titled "Ladybyte | Close this parent". Its child should
   close with it. After four seconds the test requests closure automatically.

Escape or closing a window (except the parent in step 3) skips the current case. The checks assert SDL's
reported size and visibility. Inspect the colors, decorations and title changes
visually. A window manager that forces tiling may override the requested sizes.

On Hyprland with SDL 3.4.22 the Wayland driver kept the original size during
the resize check, even after synchronization. To compare with X11 when
XWayland is available, run
`SDL_VIDEO_DRIVER=x11 cmake --build build --target check-window-visual`.
