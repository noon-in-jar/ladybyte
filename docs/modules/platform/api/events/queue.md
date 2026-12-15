# Queue

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

Platform uses the [Core queue](../../../events.md) with an optional Platform coalescer. Producers can share a queue across threads.

A default Application queue has unlimited capacity. Standalone queues can
set a capacity and select a PMR resource. The resource must outlive queue
storage and any batches still using it. See `Publication` in the
{ref}`Core event declarations <events-and-application-loops>`
for success, merge, capacity, shutdown and allocation outcomes. A blocking
wait can also return after an explicit wake; re-check the queue.
`WakeTarget` is the Core interface for signaling a native wait bridge.

Avoid draining an application’s queue externally because Application
synchronizes state as it consumes the queued events.

## `EventQueue`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::EventQueue
```

## `coalesceEvents`

Header `<ladybyte/platform/events.h>`.

```{doxygenfunction} ladybyte::platform::coalesceEvents
```

## Publish a typed event

A standalone queue of capacity 16 accepts a synthetic key event. Check the publication result before trying to consume it.

```cpp
using namespace ladybyte::platform;
EventQueue queue(16);
const auto result = queue.publish({KeyPressed{44}, 1, 0, true});
if (result == Publication::Published) {
    if (const auto event = queue.pop())
        std::cout << event->metadata.sequence << '\n';
}
```
