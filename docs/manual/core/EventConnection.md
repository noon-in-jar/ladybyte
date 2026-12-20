# EventConnection

Move-only subscription handle. Its weak state allows the dispatcher to expire independently.

## Example

```cpp
core::EventConnection token;
core::EventDispatcher events;
auto source = events.subscribe([](const core::Event&) {});
token = std::move(source);
if (token.isConnected()) token.disconnect();
```

## Behavior and constraints

Discarding a returned token immediately disconnects. Disconnecting twice is safe. Keep all access on the [dispatcher](EventDispatcher.md) thread.

[API Reference · core::EventConnection](api:core::EventConnection)
