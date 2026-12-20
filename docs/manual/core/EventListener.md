# EventListener

Implement a stateful receiver when several subscriptions share an object. Typed filtering happens before the virtual call.

## Example

```cpp
struct Counter final : core::EventListener {
  int count = 0;
  void onEvent(const core::Event&) override { ++count; }
};
core::EventDispatcher events;
Counter counter;
auto all = events.subscribe(counter);
auto clicks = events.subscribe<ui::Clicked>(counter);
events.publish(ui::Clicked{}); // count becomes 2
```

## Behavior and constraints

Include `<ladybyte/ui.h>` for Clicked. Both subscriptions borrow the listener. Declare it before the [connections](EventConnection.md) so destruction disconnects first.

[API Reference · core::EventListener](api:core::EventListener)
