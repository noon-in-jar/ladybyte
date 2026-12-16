# System and display events

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [display scaling guide](../../guide/display-scaling.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `DisplayConfigurationChanged`

Header `<ladybyte/platform/events.h>`.

Backends emit this after a display topology or configuration change. Treat it
as a signal to call `Context::enumerateDisplays()` and re-query any display
observations you cache. A zero ID means the host did not identify one display.
Context-owned observers publish topology updates even when no application
window exists. When a refresh changes the topology, connection or disconnection
events are queued after the registry is updated, followed by the configuration
notification. Native callbacks enqueue events; subscribers run during the
normal Context dispatch step. Enumeration from a subscriber returns the latest
committed snapshot and does not recursively collect native events. If native
collection fails, enumeration reports `Failed`; it does not substitute an empty
snapshot. The event queue has finite capacity, so refresh the complete snapshot
after overflow instead of relying only on event deltas.

```{doxygenstruct} ladybyte::platform::DisplayConfigurationChanged
:members:
```

## `DisplayConnected`

Header `<ladybyte/platform/events.h>`.

Display connection announcement. The ID is a Ladybyte identity, independent
of any host ID.

```{doxygenstruct} ladybyte::platform::DisplayConnected
:members:
```

## `DisplayDisconnected`

Header `<ladybyte/platform/events.h>`.

Display removal. The identity is retired before subscribers receive the event.

```{doxygenstruct} ladybyte::platform::DisplayDisconnected
:members:
```

## `FilesDropped`

Header `<ladybyte/platform/events.h>`.

Declared payload with no native producer in this checkout.

```{doxygenstruct} ladybyte::platform::FilesDropped
:members:
```

## `PowerStateChanged`

Header `<ladybyte/platform/events.h>`.

Declared payload with no native producer in this checkout.

```{doxygenstruct} ladybyte::platform::PowerStateChanged
:members:
```

## `ThemeChanged`

Header `<ladybyte/platform/events.h>`.

Declared payload with no native producer in this checkout.

```{doxygenstruct} ladybyte::platform::ThemeChanged
:members:
```

## Track a reported display change

Subscribe to the full event when you need both the payload and its routing metadata.

```cpp
using namespace ladybyte::platform;
auto display_change = app.events().subscribe([](const Event &event) {
    if (const auto *change = event.get<DisplayConfigurationChanged>())
        std::cout << "window " << event.metadata.window.value
                  << ", display " << change->display.value << '\n';
});
```
