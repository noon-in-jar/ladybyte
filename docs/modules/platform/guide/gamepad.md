# Gamepad input

Platform defines controller payloads and snapshots. Native controller
discovery and polling are currently unimplemented. A program with its own
poller can publish typed connection, button and axis events with a stable
device ID and an explicit window ID. Read the matching snapshot after dispatch.

Sticks are clamped to [-1, 1], triggers to [0, 1], and nonfinite values
become zero in snapshots. Event listeners still see the original reading.
Disconnection releases held controls and clears axes for the matching
device. See [gamepad payloads](../api/events/gamepad.md) and the [synthetic
example](../examples/input-visualizer.md).

## Read an analog snapshot

Using the window and device IDs selected by the poller, check that the axis has reported a value.

```cpp
using namespace ladybyte::app;
const auto &controller = app.input().state(id, device);
if (const auto stick = controller.axes.find(Axis::LeftX);
    controller.connected && stick != controller.axes.end())
    std::cout << stick->second << '\n';
```
