# Platform

```{module-badge} platform
```

Platform provides native windows, application lifecycle, event routing, input
snapshots and software presentation for LadyByte. Link it when you need an
application loop, native surface or testable in-memory framebuffer. UI widgets
and game rendering systems are separate consumers of this infrastructure.

::::{container} module-metadata
| | |
| --- | --- |
| Public namespace | `ladybyte::app` |
| Build-tree target | `ladybyte::platform` and compatibility alias `ladybyte::app` |
| Library target | `ladybyte-app` (for example, `libladybyte-app.a` in a Unix static build) |
| Entry headers | `ladybyte/app/application.h`, `window.h`, `events.h`, `input.h` under `ladybyte/app/` |
| Public dependencies | Core and Graphics |
| Backend families | Windows, macOS, Linux, Android, iOS, Web and Headless |
| Maturity | Early development. Desktop, hosted and synthetic features have different coverage. |
::::

Both aliases refer to the same target. They select the same headers and
implementation and may be used interchangeably inside a source build.
The [compatibility tables](compatibility.md) show which features have native producers.

## Quick start

This program reports lifecycle events and performs an orderly quit without a
display server. Configure and run it using [Getting started](getting-started.md).

```{literalinclude} ../../../examples/platform/hello-application.cpp
:language: cpp
```

:::::{container} module-cards
::::{container} module-card
[Developer guide](guide/index.md)

Build a loop, route input and present a frame.
::::
::::{container} module-card
[API reference](api/index.md)

Browse declarations by component and event family.
::::
::::{container} module-card
[Native backends](backends/index.md)

Configure desktop and hosted applications.
::::
::::{container} module-card
[Examples](examples/index.md)

Build and run complete C++23 programs.
::::
:::::

```{toctree}
:maxdepth: 1

getting-started
guide/index
api/index
backends/index
examples/index
architecture/index
compatibility
troubleshooting
changelog
```
