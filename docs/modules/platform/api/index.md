# Platform API reference

```{module-badge} platform
```

Declarations are extracted from public headers by Doxygen and rendered
through Breathe. Platform owns `ladybyte::app` and links through
`ladybyte::platform`. The [Core API](../../../reference/api.md) defines
the generic dispatcher, queue and subscription infrastructure used here.

The four Platform entry headers declare no public macros. The build target
provides `LADYBYTE_HAS_APP=1` for Platform consumers and adds
`LADYBYTE_HAS_WINDOWING=1` when native support is enabled. These flags describe
the build and do not replace [live capability queries](capabilities.md).

## Use the Platform API

```{literalinclude} ../../../../examples/platform/headless-testing.cpp
:language: cpp
```

```{toctree}
:maxdepth: 1

application
window
window-config
window-state
lifecycle
execution
capabilities
events/index
input
presentation
types
```
