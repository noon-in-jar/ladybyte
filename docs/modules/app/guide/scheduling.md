# Deferred work and redraw

On the owner thread call `schedule(delay, callback)`. Negative delays
become zero. Due work runs after the event batch and before the update.
The frame samples one time for due-work processing. A callback can queue
further work, which may run in this or a later frame depending on its
deadline. Empty callbacks and requests during stopping or termination fail.

`onRedraw(id, weak)` takes a weak reference to an owner-thread callable.
Keep the strong pointer while the window uses it. Only one live listener
can occupy the slot. `requestRedraw(id)` calls the listener synchronously
when one is present. Schedule expensive drawing and avoid recursively
requesting redraw from that listener. Backend redraw notifications depend
on the native adapter. Shutdown can discard pending work. See the
[deferred quit example](../../platform/examples/hello-application.md).

## Defer a redraw to the frame loop

Keep this listener alive for as long as redraw requests should be delivered.

```cpp
using namespace ladybyte::app;
bool dirty = false;
auto redraw = std::make_shared<Application::Redraw>([&dirty] { dirty = true; });
if (app.onRedraw(id, redraw))
    app.schedule(std::chrono::milliseconds(16), [&app, id] { app.requestRedraw(id); });
```
