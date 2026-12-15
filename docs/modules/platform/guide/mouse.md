# Mouse and scroll

Pointer positions typically use client coordinates with the origin at
the upper left. Desktop keyboard and pointer devices normally use different
IDs. Read the reported device from metadata.

`MouseMoved::relative` marks a delta sample with no new absolute position.
The Win32 `rawMouse` option adds relative counts to normal pointer traffic.
The snapshot accumulates both streams for a given device. Subscribe to
`MouseMoved` and select the relative flag when the distinction matters.
`MouseScrolled` keeps line and pixel units separate. Capture loss cancels
held mouse buttons through synthetic releases. See the [mouse API](../api/events/mouse.md)
and [input visualizer](../examples/input-visualizer.md).

## Separate relative motion from absolute position

Use the event flag to select the stream, and keep the two values in their own coordinate units.

```cpp
using namespace ladybyte::app;
Point pointer{};
Point relative{};
auto mouse = app.events().subscribe<MouseMoved>(
    [&](const MouseMoved &event) {
        if (event.relative) {
            relative.x += event.delta.x;
            relative.y += event.delta.y;
        } else {
            pointer = event.position;
        }
    },
    {.window = id});
```
