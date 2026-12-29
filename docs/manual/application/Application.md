# Application

Owns a platform manager and one [WindowUiHost](WindowUiHost.md) per window. Call `initialize()` explicitly or let the first window initialize SDL video. Pass a [WindowDescriptor](../platform/WindowDescriptor.md) to override defaults.

## Example

```cpp
application::Application app;
auto started = app.lifecycle.subscribe<application::Startup>([&](const auto&) {
  app.scheduleAfter(std::chrono::seconds(5), [&] { app.requestQuit(); });
});
if (!app.initialize()) return 1;
auto first = app.createWindow();
if (!first) return 1;
auto& root = (*first)->createElement<ui::Panel>();
root.createElement<ui::Label>("Ready");
auto second = app.createWindow({.title = "Tools", .width = 320});
if (!second) return 1;
auto result = app.run();
if (!app.shutdown()) return 1;
return result ? 0 : 1;
```

## Lifecycle

Use and destroy the application on the main thread. The SDL3 backend shares the process event queue. Drive one loop at a time. A quit request from a worker thread is unsupported.

Keep each [event connection](../core/EventConnection.md) alive to receive synchronous notifications through `app.lifecycle`. Subscriptions survive explicit shutdown and reinitialization.

1. `initialize()` acquires a video reference and publishes `Initialized` once. Repeating it succeeds without another event. On platform failure, `isInitialized()` stays false and you can retry.
2. `run()` starts the loop. Each initialized run publishes `Startup` before checking for windows, so a listener can create the first window. An uninitialized run returns success immediately. A pending quit skips startup.
3. `requestQuit()` sets `quitRequested()` and publishes `QuitRequested` once per pending request. An approved native SDL quit uses the same path. The current callback and platform event batch can finish. No further timers run in that loop. Closing the last window also ends the loop without requiring a quit request.
4. Returning from `run()` clears the request. Surviving hosts and pending timers remain available for another run. Call `shutdown()` to discard timers, reset gamepad routing, destroy hosts, then release native windows and video. All borrowed hosts become invalid. An initialized application publishes `Shutdown` after cleanup. Repeated shutdown is harmless. Destruction performs cleanup silently. Process-wide SDL shutdown remains the caller’s responsibility.

Call `run()` and `shutdown()` outside callbacks. Both return errors during a run or lifecycle notification. Use `requestQuit()` inside callbacks and wait for the loop to return before releasing resources. During shutdown, window creation and initialization fail and timer and quit requests are ignored. Listener exceptions propagate and stop delivery. Completed initialization or cleanup stays in effect.

## Managing windows

Use `windowCount()` for the live count and `windowIds()` for a creation-order snapshot.
Keep IDs in timers and look them up with `getWindow(id)` when the callback runs.
Zero, foreign and closed IDs return null. Borrowed host pointers expire on closure or
shutdown. Discard IDs on shutdown.

`activeWindow()` returns the host that most recently received keyboard focus, or
null before focus arrives and after that window loses focus, hides, minimizes or
closes. Focus depends on events delivered by the desktop and can lag until polling.
Gamepad targeting remains independent.

`app.requestClose(id)` returns false for an unknown ID. A true result queues a
request for the loop. The host's `requestClose()` and an approved native close button use the
same path. Duplicate pending requests coalesce. Hosts stay live during callbacks.

Keep a `WindowClosing` subscription to protect unsaved work. For example, given
a live editor host and an application-owned document flag, use the following guard.

```cpp
auto editorId = editor.id();
auto guard = app.lifecycle.subscribe<application::WindowClosing>(
  [&](const auto& event) {
    if (event.windowId == editorId && unsaved) {
      event.cancel();
    }
  });
```

Cancellation consumes that attempt. After saving or confirming discard, clear
`unsaved` and call `app.requestClose(editorId)` again. For asynchronous prompts,
cancel synchronously and retry from a later callback. Parent closure checks the
parent and descendants in creation order. A veto stops that cascade before any
removal. A throwing listener propagates out of `run()` and leaves the affected
tree alive.

Quit and shutdown are separate. Check unsaved documents before explicit shutdown,
which skips close guards. During the loop Ladybyte asks SDL to disable
[automatic quit on last-window close](https://wiki.libsdl.org/SDL3/SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE)
and restores the previous setting afterward. This hint is process-wide. A higher
priority override or an independent quit event can still end the run with live hosts.

## Native back, close and quit actions

`Context::nativeActions` is the same API in imperative C++ and LBX-mounted UI.
On Android, the system Back button and committed Back gesture use the same event
queue. Open dismissible overlays and the active navigation controller take
precedence. A navigation guard that refuses to leave a page consumes Back;
it must not accidentally exit the app. At the root, an unhandled Back closes
the last window, returns from the application loop and finishes the Activity.

Native window-close buttons on SDL desktops and AppKit generate `NativeAction::Close`;
an OS application-quit request generates `NativeAction::Quit`. A global SDL quit
targets the active window (or the first live host if none is focused). Each
unhandled request performs its normal platform action. No listener is required.
The previously documented `WindowClosing` veto still runs for SDL window removal.

Subscribe to `ui::NativeActionRequested` on the context and retain the returned
connection for the lifetime of the screen/application. Calling `cancel()`
synchronously consumes that attempt. You can show a modal, save data asynchronously,
or simply keep the app open. `exit()` is an explicit application-level graceful
exit after confirmation; it does not reissue the native request. Close/quit
listeners do not run for explicit `app.requestQuit()`, OS-forced teardown, Home,
or backgrounding. A native close veto is separate from application quit.

### Optional exit-confirmation modal

This example uses the existing declarative `Dialog` widget (the same builder can
be expressed using LBX). The connection must live as long as the mounted UI,
not as a local in an initialization function that immediately returns.

```cpp
namespace d = ladybyte::ui::declarative;
using namespace ladybyte::ui;

d::State<bool> confirmExit{false};
auto backGuard = context.nativeActions.events.subscribe<NativeActionRequested>(
    [confirmExit](const NativeActionRequested& event) {
        event.cancel();
        confirmExit.set(true);
    });

d::setContent(context,
    d::Panel(
        d::Label("Home"),
        d::Dialog(
            d::Label("Exit the app?"),
            d::Button("Stay").onClick([confirmExit] {
                confirmExit.set(false);
            }),
            d::Button("Exit").onClick([&context] {
                context.nativeActions.exit();
            })
        ).modal(true).bindOpen(confirmExit)
    )
);
```

On Android, pressing Back again while this modal is open dismisses it; it does
not exit. A custom navigation stack can cancel the root event and handle Back
itself. Without focus, a single visible enabled navigation scope is selected;
applications with multiple independent scopes should route Back explicitly.

| Host | Native actions |
| --- | --- |
| Android API 28–32 | Hardware Back and legacy system Back |
| Android API 33+ | Hardware Back and committed system Back gesture |
| Windows/Linux/macOS SDL | Window close and OS quit |
| macOS AppKit | Window close and application Quit (including Cmd+Q) |
| iOS/Web | Same event API available; no system exit interception or programmatic termination |

Android uses the platform callback at default priority so the IME can consume
its own Back action; the framework does not intercept Home or Recents. A cancelled
gesture produces no action. The Web tab/history and iOS lifecycle are owned by
their hosts. Use `context.nativeActions.canExit()` before offering an explicit
exit button on those platforms. `exit()` returns false when unavailable.

## Event loop

Borrow the single `application::EventLoop` from `app.eventLoop()`. Its lifetime
ends with the application. Join producers before destroying the application.
Only task submission and cancellation are thread-safe. To quit from a worker,
use `app.eventLoop().post([&app] { app.requestQuit(); })`.

Given a live `WindowUiHost& host` and an element named `label` in that window,
schedule work on the UI thread as follows.

```cpp
using namespace std::chrono_literals;
auto& loop = app.eventLoop();
loop.post([&label] { label.setText("Ready"); }, label.lifetime());
auto refresh = loop.scheduleEvery(1s, [&host] {
  host.ui().invalidatePaint();
}, host.lifetime());
loop.scheduleAfter(5s, [&loop, refresh] { loop.cancel(refresh); });
```

- `post` queues work without calling it inline. Nonpositive one-shot delays
  behave like `post`. Delays use the steady clock. Repeats wait one positive
  interval before the first call and after each completion. Missed ticks do not accumulate.
- Each submission returns a loop-local task ID. Zero means rejection, including
  empty callbacks, expired guards and invalid intervals. `app.scheduleAfter`
  keeps its void signature and discards the ID.
- `cancel(id)` returns true when it removes pending work or stops an active
  repeat. It cannot interrupt a claimed invocation. Cancellation may release
  captures on the cancelling thread. Keep thread-affine resources on the UI thread.
- Obtain guards on the main thread. Pass the weak token directly and never retain
  a strong reference to it. The loop checks it immediately before invocation.
  Destroy guarded objects on the main thread. Expired tasks can retain captures
  until their deadline, cancellation or shutdown. The host's `ui().schedule`
  supplies its window guard automatically. Unguarded application tasks can
  outlive any window. Supply an element guard when borrowing a shorter-lived widget.
- Work can queue before first initialization. Dispatch requires a running application
  with a live window. Tasks posted by callbacks wait for another iteration.
  Exceptions propagate from `run()` and end the throwing task. Shutdown rejects
  submissions until successful reinitialization, discards pending callbacks,
  closes both libuv handles and drains close processing before releasing SDL.

### Native integration

SDL owns main-thread input and waiting. Each iteration polls SDL, pumps
[libuv without blocking](https://docs.libuv.org/en/v1.x/loop.html), invokes due
tasks outside the queue lock, processes closing windows and paints. Keep callbacks
short because they share the UI thread. One [timer](https://docs.libuv.org/en/v1.x/timer.html)
tracks the earliest deadline. A synchronized queue preserves submissions when
[async notifications](https://docs.libuv.org/en/v1.x/async.html) coalesce.
Workers also [push an SDL event](https://wiki.libsdl.org/SDL3/SDL_PushEvent)
during native waits. Waits are capped at 100 ms so filtered wake events cannot
strand work. This causes periodic idle wakeups. Native modal loops and long
callbacks can delay delivery. Local validation covered Linux SDL dummy and
Wayland. Windows and macOS still need native validation.

See [native child windows and overlays](../ui/Overlay.md) for popups and modals.

See the [desktop recipe](../../cookbook/Desktop.md).

[API Reference · application::Application](api:application::Application)
