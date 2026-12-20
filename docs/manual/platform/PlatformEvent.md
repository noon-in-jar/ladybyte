# PlatformEvent

Common base for SDL notifications. A targeted event reaches the owning context then its window. Untargeted events broadcast to contexts and windows.

## Example

```cpp
auto all = context.getEventDispatcher().subscribe<platform::PlatformEvent>(
  [](const auto& event) { auto timestamp = event.timestampNs; });
auto keys = window.getEventDispatcher().subscribe<platform::KeyEvent>(
  [](const auto& key) { if (key.repeat) return; });
auto text = window.getEventDispatcher().subscribe<platform::TextInputEvent>(
  [](const auto& event) { auto copy = event.text; });
context.pollEvents();
```

## Behavior and constraints

Filter by base, family or concrete type through [EventDispatcher](../core/EventDispatcher.md). Zero window ID means no target. Native codes and masks follow SDL3. Use scan codes for physical keys, key codes for layout and text input for committed strings. Editing events carry composition. Mouse, touch, pen, display, drop, device, sensor, render and lifecycle events share the same subscription path. Quit is a notification. Destroyed events can carry expired IDs.

[API Reference · platform::PlatformEvent](api:platform::PlatformEvent)

## Payload lifetime and device support

Text, candidate lists, file drops and clipboard MIME types are copied into events.
The two pointer fields on UserEvent remain borrowed from the sender.
Unrecognized types produce UnknownEvent. The context initializes video alone.
Device events can require additional subsystems, opened devices or permissions.
Polling cannot recover notifications emitted only through a native callback.

Pinch, screen keyboard and display usable-bounds notifications require SDL 3.4
headers. On SDL 3.2.12 and later, wheel events can also supply whole ticks.

```cpp
auto wheel = window.getEventDispatcher().subscribe<platform::MouseWheelEvent>(
  [](const auto& event) {
    float vertical = event.flipped ? -event.deltaY : event.deltaY;
    // Keep fractional motion for smooth scrolling.
  });
```
