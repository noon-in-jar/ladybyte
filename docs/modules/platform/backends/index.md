# Native backends

Desktop hosts allow Platform to pump and wait for native events.
Android, iOS and Web use callback-driven host execution. A compiled backend
can still depend on a live display, SDK feature, compositor or host object.
See [runtime capability detection](../guide/capabilities.md).

## Open the desktop default backend

```{literalinclude} ../../../../examples/platform/hello-window.cpp
:language: cpp
```

```{toctree}
:maxdepth: 1

windows
macos
x11
wayland
android
ios
web
headless
```
