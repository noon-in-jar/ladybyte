# Event

Abstract polymorphic root for synchronous and queued notifications. Derive publicly so RTTI filters can match the hierarchy.

## Example

```cpp
struct Message : core::Event { int value = 0; };
struct Ready final : Message {};
core::EventDispatcher events;
auto token = events.subscribe<Message>([](const Message& e) {});
events.publish(Ready{});
```

## Behavior and constraints

The dispatcher borrows the payload. Copy data needed after delivery. Use [EventBus](EventBus.md) to retain an event for later delivery.

[API Reference · core::Event](api:core::Event)
