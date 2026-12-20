# EventDispatcher

Publishes borrowed events immediately in subscription order. Choose a typed callback, an unfiltered callback or an [EventListener](EventListener.md).

## Example

```cpp
struct Ready : core::Event {};
core::EventDispatcher events;
auto all = events.subscribe([](const core::Event&) {});
auto one = events.subscribe<Ready>([](const Ready&) {});
events.publish(Ready{});
```

## Behavior and constraints

The dispatcher owns callbacks. Captured references must survive delivery. Empty callbacks return disconnected handles. New subscriptions participate from the next publication, including nested publication. Disconnect skips pending calls. Exceptions propagate and stop delivery. Keep the dispatcher alive on one thread until publish returns.

[API Reference · core::EventDispatcher](api:core::EventDispatcher)
