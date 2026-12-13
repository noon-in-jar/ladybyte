# Events and application loops

Link `ladybyte::app` for the application loop, windows and input state.
Include `<ladybyte/app/events.h>` for native payloads and routing types in
`ladybyte::app`. Link `ladybyte::core` and include `<ladybyte/core/events.h>`
for generic events, queues, dispatchers and signals.
The original [Window API](../platforms/index.md) still works for programs
that only want to open and poll a window.

## A desktop application

Keep the returned subscriptions alive. A window ID of zero means that the
requested window could not open. Close and quit are separate decisions so
an application can keep running after its last window closes.

```cpp
#include <ladybyte/app/application.h>
using namespace ladybyte::app;

int main() {
    Application app;
    if (!app.start()) return 1;
    auto id = app.open();
    if (!id) return 2;

    bool unsaved = false;
    auto guard = app.events().subscribe<WindowCloseRequested>(
        [&](const auto &, DispatchContext &ctx) {
            if (unsaved) ctx.preventDefault();
        }, {.stage = Stage::Filter, .window = id});

    auto quit = app.events().subscribe<WindowDestroyed>(
        [queue = app.publisher()](const auto &) {
            queue->publish({ApplicationQuitRequested{}});
        }, {.window = id});

    return app.run(Execution::eventDriven, [&](float seconds) {
        const auto &keyboard = app.input().state(id);
        if (keyboard.keys.pressed.contains(44)) unsaved = true;
        if (keyboard.keys.pressed.contains(41)) unsaved = false;
    }) ? 0 : 3;
}
```

Here Space sets the flag and Escape clears it. For a game select
`Execution::continuous` and update or render in the callback. Its argument
is elapsed time in seconds. Use `app.window(id)` to check surface availability,
logical size, pixel size, scale and focus before drawing. The pointer can
be null before creation is dispatched and after destruction. Re-query each
frame. Surface availability alone does not guarantee a working renderer.

## Core events and signals

```cpp
#include <ladybyte/core/events.h>
#include <string>

namespace events = ladybyte::core::events;
using Progress = events::Event<std::variant<int, std::string>>;

events::EventQueue<Progress> queue;
events::Dispatcher<Progress> dispatcher;
auto listener = dispatcher.subscribe<int>([](int percent) { /* update progress */ });
queue.publish({42});
if (auto event = queue.pop())
    dispatcher.dispatch(*event);
```

An event owns its payload and metadata. Use `get<T>()` or `is<T>()` to
inspect a plain payload or a variant alternative. `subscribeAll()` receives
the full event and the dispatch context. Lower dispatch priorities run first,
and subscriptions can provide a predicate to filter events.

The queue fills in a default timestamp with the monotonic clock and assigns
sequence numbers in publication order when the metadata exposes those fields.
A successful merge uses the newest sequence. Platform events include a window
ID, device ID and synthetic flag under `event.metadata`. Synthetic releases
generated during native dispatch share the triggering event's sequence and time.

A capacity of zero allows unlimited growth. An optional coalescer receives the
last queued event and the incoming event under the queue lock. It can update
the incoming event and return true to replace the tail. Queue entries and
batches from `take()` use the supplied PMR resource, which must outlive both.
Use a thread-safe resource if queue operations overlap with batch destruction.
`publish()` returns `Published`, `Merged`, `Full`, `Closed` or `NoMemory`.
Allocating a payload before publishing or allocating a batch can still throw.

`Signal<Args...>` runs connected callbacks synchronously in registration
order. Keep the connection returned by `connect()` alive, or call
`disconnectAll()` to deactivate every connection. Dispatch and signal
operations run on their owning thread. Queue producers can run concurrently.

## Platform publication and routing

Only consecutive motion, resize, framebuffer resize, touch motion and
compatible scroll samples merge. Window, device, synthetic flag, relative
mode, scroll unit and touch identity must match where applicable. Absolute
positions keep the newest value and deltas add. Pass `true` to the Application
constructor to opt in. Leave it off for individual input samples.

Use `pop()` for one event or `take(n)` for a FIFO batch. `clear()` deliberately
discards pending events. `shutdown()` stops publication and wakes waiters.
Existing events remain readable. `wait(timeout)` also accepts an explicit
wake, so check the queue again. The native wait target belongs to Application.
Replacing it or draining its queue externally interferes with the loop.

## Routing and input

Each frame clears transition sets, pumps native events, optionally sleeps,
takes one batch and synchronizes state before delivering each event. Stages run
in filter, UI, application and game order. Within a stage registration order
wins. All supplied category, window and device filters must match. UI and game
handlers are optional. A new subscription starts with the next dispatch.
Destroying or resetting a subscription suppresses future invocations. An
already executing callback can finish. Recursive dispatch returns an empty
result. Publish to the queue for the next batch instead.

- `markHandled()` records a decision that later listeners can inspect.
- `stopPropagation()` skips remaining listeners for this event.
- `preventDefault()` returns true for a cancellable window close. Native close
  hooks defer destruction until dispatch. Synchronous OS replies, such as
  Wayland configure acknowledgements, stay in the adapter.

`app.input().state(window, device)` exposes down, previous, pressed and released
sets, modifiers, pointer position, accumulated movement, scroll by unit,
contacts and gamepad state. Both transition sets can contain the same key.
Common keyboard positions use USB HID keyboard usages. Unmapped positions and
logical key values are backend-dependent. Use committed TextInput for text
and composition events for preedit. Desktop keyboard and pointer devices
normally use 0 and 1. Read the actual device ID from the event for touch,
raw input and controllers. Positions start at the upper left and increase
right and down. Controller state clamps sticks to [-1, 1] and triggers to
[0, 1]. A device poller can publish typed gamepad events directly.

Focus loss, suspension, backgrounding and surface loss reset affected state.
Capture loss releases pointer buttons. Disconnection clears the device.
Recovery dispatches synthetic releases and touch cancellations immediately
after the triggering event. Window destruction retires its state.

## Scheduling and threads

Create, run and destroy Application on the main UI thread. Keep dispatch,
state access, scheduling and window operations on that thread. Do not destroy
the application from its callbacks. Publish a quit request instead. Worker
threads can retain a copy of `publisher()` and call `publish` or `wake` after
the owner has started. A retained queue survives application shutdown and
rejects subsequent publications. Queue locks are released before wake targets
or handlers run. A standalone queue must outlive all its users.

`start()` enters initializing and queues ApplicationStarted. Dispatch enters
running. Suspend and resume toggle running and suspended. Invalid transitions
are logged and ignored. Suspension suppresses updates. Activation, visibility,
window focus and surface lifetime are independent. Quit enters stopping,
closes windows, drains final events and terminates. Explicit `shutdown()` is
immediate and skips pending callbacks. Release mobile resources on surface
loss and background notifications even when no quit notification arrives.

Event-driven mode waits for native input, publication, explicit wake, the
optional idle interval or the next scheduled callback. Use `schedule(delay, fn)`
on the owner thread. A producer can publish a typed event to request work.
For deterministic stepping call `frame()` with the default zero timeout.

```cpp
Application app;
app.start();
auto id = app.open({.backend = WindowBackend::Headless});
auto producer = app.publisher();
producer->publish({KeyPressed{44}, id, 0, true});
producer->publish({KeyReleased{44}, id, 0, true});
app.frame();
const auto &keys = app.input().state(id).keys;
// Both keys.pressed and keys.released now contain 44.
```

On UIKit, Web and supported Android builds, `run(Execution::host, update)`
registers a frame callback and returns immediately. Keep the application and
subscriptions alive in host storage. A host with its own scheduler can call
`frame(update)` directly. Never use a blocking loop in a browser callback.

## Backend coverage

`capabilities(backend)` reports compiled features. Automatic and unavailable
backends return empty capabilities. Use `app.features(id)` after opening for
live capabilities including XIM, XI2 and Wayland seat availability. Device,
compositor, OS permissions and host integration determine actual delivery.

| Platform | Status | Coverage and limits |
| --- | --- | --- |
| Headless | Implemented and verified | Synthetic events, lifecycle, waits, scheduled work, transitions and close policy. Native input is unsupported. |
| macOS | Partially implemented, verified subset | AppKit pump, two windows, resize, backing pixels, text, marked text, pointer, key release, close policy and worker wake tested. Activation uses notifications. Host app delegate and menus remain host-owned. |
| Windows | Implemented but unverified paths | Win32 messages, wait handle, UTF-16, IME, DPI and optional raw mouse. Raw registration affects the process. DPI awareness is host-configured. |
| X11 | Partially implemented | Xlib and XKB syntax checked without Xi. XIM committed text and optional XI2 touch require server support. Preedit and per-monitor DPI are not implemented. |
| Wayland | Partially implemented, unverified | Fixed-size xdg-shell, one seat, XKB repeat, integer output scale and optional text-input-v3. No fractional scale, surrounding-text editing or global positioning. |
| Android | Partially implemented, unverified | NativeActivity callbacks, Looper input, surface recreation and Choreographer on API 24+. No JNI text editor bridge or IME commits. Activity mode uses display density. A bare surface uses pixels. |
| iOS | Partially implemented, unverified | Host scene, UIKit notifications, touch, hardware keys, UIKeyInput and display link. Full marked-text editing is not implemented. |
| Web | Implemented but unverified paths | Animation frames, canvas sizing, pointer, visibility, keyboard and composition. Browser policy may deny gesture requests. Blocking waits are unsupported. |
| Native controller polling | Not implemented | Publish controller events from a poller. Several system payloads including file drops, theme and power have no native producer. |

For Android use `WindowConfig::activity` with an exclusive NativeActivity during
creation, before input and window callbacks, with an unused instance field.
The adapter owns the callback slots while attached. Alternatively use the
[existing host surface path](../platforms/index.md) and supply lifecycle and
input yourself. On iOS pass the window scene from the scene delegate. On Web
supply an existing canvas. Use `keyboardVisible(id, true)` to focus the text
control on Web or request a mobile keyboard. Set `fullscreenOnPress` or
`lockPointerOnPress` before opening a browser window for synchronous gesture
requests. Unsupported options fail to open. On Windows `rawMouse` opts into
relative counts alongside ordinary pointer motion.

## Extending and testing

The private Surface owns native resources and translates callbacks through
its queue sink. Window selects a factory. Waiter combines native readiness
with cross-thread wake-up. FrameDriver owns hosted scheduling. To add a
backend implement the factory, pump and appropriate wait or host interface,
declare capabilities, and restrict sources and SDK libraries in Platform
CMake. Detach listeners before releasing the surface. Keep native types out
of Core. Test close policy, loss of focus and teardown with pending input.

```sh
cmake -S . -B build/headless -DLADYBYTE_WINDOWING=OFF
cmake --build build/headless
ctest --test-dir build/headless --output-on-failure
```

Use separate build trees with `-DLADYBYTE_SANITIZERS=address,undefined` and
`-DLADYBYTE_SANITIZERS=thread` where supported. For desktop checks enable
`LADYBYTE_WINDOW_EXAMPLE` and run `ladybyte-display-check`. On macOS also run
`ladybyte-events-check` in a graphical session. The latter drives native view
methods with constructed events. It does not automate physical devices or an
external IME. Initialize [logging](logging.md) for backend diagnostics.
Inspect `publisher()->stats()` for queue pressure and `app.stats()` for dispatch
count and the last event's latency and processing duration.
