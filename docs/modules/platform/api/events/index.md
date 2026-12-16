# Platform events

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

Platform specializes the [Core event envelope](../../../events.md) with an owning variant. See [metadata and routing](../../guide/events.md).

To subscribe to any payload listed here, use its type as the template
argument. For example, this listener observes focus changes for a single
managed window. Retain the returned connection throughout the listener’s
lifetime.

```cpp
bool focused = false;
auto listener = app.events().subscribe<ladybyte::platform::WindowFocused>(
    [&focused](const ladybyte::platform::WindowFocused &) { focused = true; },
    {.window = id});
```

[Event monitor](../../examples/event-monitor.md) shows how to receive entire
envelopes, including source IDs, sequence numbers and synthetic flags.

```{toctree}
:maxdepth: 1

loop
queue
dispatcher
keyboard
mouse
gamepad
application
window
surface
touch
text
system
additional
```

## `Category`

Header `<ladybyte/platform/events.h>`.

```{doxygenenum} ladybyte::platform::Category
```

## `Event`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::Event
```

## `EventMetadata`

Header `<ladybyte/platform/events.h>`.

```{doxygenstruct} ladybyte::platform::EventMetadata
:members:
```

## `Payload`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::Payload
```

## `category`

Header `<ladybyte/platform/events.h>`.

```{doxygenfunction} ladybyte::platform::category
```

## `eventTime`

Header `<ladybyte/platform/events.h>`.

```{doxygenfunction} ladybyte::platform::eventTime
```


## Routing and event identity

```{doxygenenum} ladybyte::platform::EventScope
```

```{doxygenenum} ladybyte::platform::EventType
```

```{doxygenfunction} ladybyte::platform::scope
```

```{doxygenfunction} ladybyte::platform::type
```
