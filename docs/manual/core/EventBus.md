# EventBus

Extends [EventDispatcher](EventDispatcher.md) with a FIFO queue. Subscriptions are evaluated at delivery time.

## Example

```cpp
struct Ready : core::Event {};
core::EventBus bus;
Ready ready;
bus.publish(ready); // immediate
bus.post(ready); // copy
bus.post(Ready{}); // move
std::unique_ptr<core::Event> next = std::make_unique<Ready>();
bus.post(std::move(next));
bus.dispatch();
```

## Behavior and constraints

Null pointers are ignored. Posting a value through a base reference that would slice it throws std::invalid_argument. A dispatch drains its initial batch. Nested dispatch returns immediately and new posts wait. A throwing listener consumes the current event and leaves the rest queued. Destruction discards pending events.

[API Reference · core::EventBus](api:core::EventBus)
