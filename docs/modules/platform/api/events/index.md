# Platform events

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Platform specializes the [Core event envelope](../../../events.md) with an owning variant. See [metadata and routing](../../guide/events.md).

To subscribe to any payload listed here, use its type as the template
argument. For example, this listener observes focus changes for a single
managed window. Retain the returned connection throughout the listener’s
lifetime.

```cpp
bool focused = false;
auto listener = app.events().subscribe<ladybyte::app::WindowFocused>(
    [&focused](const ladybyte::app::WindowFocused &) { focused = true; },
    {.window = id});
```

[Event monitor](../../examples/event-monitor.md) shows how to receive entire
envelopes, including source IDs, sequence numbers and synthetic flags.

```{toctree}
:maxdepth: 1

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
```

## `Category`

Header `<ladybyte/app/events.h>`.

```{doxygenenum} ladybyte::app::Category
```

## `Event`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::Event
```

## `EventMetadata`

Header `<ladybyte/app/events.h>`.

```{doxygenstruct} ladybyte::app::EventMetadata
:members:
```

## `Payload`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::Payload
```

## `category`

Header `<ladybyte/app/events.h>`.

```{doxygenfunction} ladybyte::app::category
```

## `eventTime`

Header `<ladybyte/app/events.h>`.

```{doxygenfunction} ladybyte::app::eventTime
```
