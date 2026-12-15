# Creating and controlling windows

Include `<ladybyte/platform/window.h>`. A standalone `Window` owns its native
surface directly and can reopen after `close()`. Check `open()` and `poll()`
for failure or closure. An `Application`-owned window is addressed by ID
and exposes state and cancellable close dispatch.

Omit the backend or choose `WindowBackend::Auto` to use the native host.
On Linux, `XDG_SESSION_TYPE` determines which backend is tried first when
it is set to `wayland` or `x11`. Otherwise, `WAYLAND_DISPLAY` or
`WAYLAND_SOCKET` gives Wayland priority, and `DISPLAY` gives X11 priority
when both Wayland variables are unset or empty. With no display hints, Wayland
comes first. If creation fails, LadyByte tries the other compiled backend.
`WindowBackend::Automatic` is an alias for `WindowBackend::Auto`.
Choose an explicit backend to require it. Select `Headless` explicitly
for a display-free run. Opening rejects occupied objects, embedded NUL
titles, nonpositive dimensions, dimensions over 32767, and dimensions
whose four-byte area exceeds signed `int`. Backend-specific options
may also reject open. Mobile hosts establish actual surface sizes.

Runtime methods forward an action to the backend and report acceptance.
Several native calls initiate asynchronous changes. Use [state observations](window-state.md)
and the [compatibility table](../compatibility.md) before relying on an action.
Win32 uses a borderless fullscreen toggle. Cocoa uses the native
fullscreen transition. Where an adapter implements toggles, issue them
only when the observed state and desired state differ.

## Open, poll and close a desktop window

```{literalinclude} ../../../../examples/platform/hello-window.cpp
:language: cpp
```
