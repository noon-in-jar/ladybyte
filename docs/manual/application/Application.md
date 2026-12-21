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
3. `requestQuit()` sets `quitRequested()` and publishes `QuitRequested` once per pending request. SDL quit uses the same path. The current callback and platform event batch can finish. No further timers run in that loop. Closing the last window also ends the loop without requiring a quit request.
4. Returning from `run()` clears the request. Surviving hosts and pending timers remain available for another run. Call `shutdown()` to discard timers, reset gamepad routing, destroy hosts, then release native windows and video. All borrowed hosts become invalid. An initialized application publishes `Shutdown` after cleanup. Repeated shutdown is harmless. Destruction performs cleanup silently. Process-wide SDL shutdown remains the caller’s responsibility.

Call `run()` and `shutdown()` outside callbacks. Both return errors during a run or lifecycle notification. Use `requestQuit()` inside callbacks and wait for the loop to return before releasing resources. During shutdown, window creation and initialization fail and timer and quit requests are ignored. Listener exceptions propagate and stop delivery. Completed initialization or cleanup stays in effect.

## Event loop

The loop polls, removes closed hosts, executes due one-shot callbacks and paints dirty visible windows before waiting for input or a deadline. Empty callbacks are ignored. Timers can outlive a window, so avoid capturing its host. Check the string error on failure.

See [native child windows and overlays](../ui/Overlay.md) for popups and modals.

See the [desktop recipe](../../cookbook/Desktop.md).

[API Reference · application::Application](api:application::Application)
