# Platform API reference

```{module-badge} platform
```

Platform uses the [Core event infrastructure](../../events.md).
Link `ladybyte::platform` for `LADYBYTE_HAS_PLATFORM=1`. Native backend builds
also define `LADYBYTE_HAS_WINDOWING=1`. Use [live capability queries](capabilities.md)
to check individual features.

```{toctree}
:maxdepth: 1

identities
context
window
window-state
window-config
execution-services
capabilities
events/index
presentation
types
```

```{toctree}
:hidden:

application
lifecycle
execution
input
```
