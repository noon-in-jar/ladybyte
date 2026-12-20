# Application

Owns a platform manager and one [WindowUiHost](WindowUiHost.md) per window. The first creation initializes SDL video. Pass a [WindowDescriptor](../platform/WindowDescriptor.md) to override defaults.

## Example

```cpp
application::Application app;
auto first = app.createWindow();
if (!first) return 1;
auto second = app.createWindow({.title = "Tools", .width = 320});
if (!second) return 1;
app.scheduleAfter(std::chrono::milliseconds(500), [] { /* update shared state */ });
return app.run() ? 0 : 1;
```

## Behavior and constraints

The loop polls, removes closed hosts, executes due one-shot callbacks and paints dirty visible windows before waiting for input or a deadline. Empty callbacks are ignored. Timers can outlive a window, so avoid capturing its host. No windows means immediate success. Quit or closing the last window ends the loop. Check the string error on failure.

See the [desktop recipe](../../cookbook/Desktop.md).

[API Reference · application::Application](api:application::Application)
