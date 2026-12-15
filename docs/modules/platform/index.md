# Platform

```{module-badge} platform
```

Platform owns the native backend session through a caller-created
[`Context`](api/context.md). It provides native windows, event collection and software presentation.
The [Context event loop](guide/event-loop.md) collects and routes normalized events.
Use [App](../app/index.md) for lifecycle policy, staged dispatch and input snapshots.

| | |
| --- | --- |
| Public namespace | `ladybyte::platform` |
| Build-tree target | `ladybyte::platform` |
| Library target | `ladybyte-platform` |
| Entry headers | `ladybyte/platform.h`, `ladybyte/platform/context.h`, `ladybyte/platform/window.h`, `ladybyte/platform/events.h`, `ladybyte/platform/event_loop.h` |
| Public dependencies | Core and Graphics |

## Quick start

```{literalinclude} ../../../examples/platform/hello-window.cpp
:language: cpp
```

See [Getting started](getting-started.md) and [Compatibility](compatibility.md).

```{toctree}
:maxdepth: 1

getting-started
resource-identities
guide/index
api/index
backends/index
examples/index
architecture/index
compatibility
troubleshooting
changelog
```
