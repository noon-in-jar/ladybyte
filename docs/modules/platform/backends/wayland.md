# Linux / Wayland

Enable native windowing and `LADYBYTE_WAYLAND`. Install pkg-config,
wayland-client and xkbcommon development files, wayland-protocols and
wayland-scanner. The build uses a C compiler for generated xdg-shell
bindings. On Ubuntu install `pkg-config libwayland-dev libxkbcommon-dev
wayland-protocols`. For Wayland-only builds turn off `LADYBYTE_X11`.

[Auto selection](../guide/windows.md) prefers Wayland in a Wayland session
and can fall back to X11. Explicit Wayland disables fallback. A desktop compositor with xdg-shell and shared
memory is required. The first Wayland window opens the context's connection.
Windows share the registry, protocol managers, outputs and seat. The owner
thread dispatches events from that connection, and the wait bridge monitors
its descriptor once. Pointer and keyboard focus and per-contact touch targets
determine which window receives input.

Closing the last window leaves the connection available for later windows.
The context disconnects when it is destroyed. If the compositor disconnects,
polling retires the affected windows and the connection remains unavailable
until the context is recreated. Automatic selection can still try X11.

The adapter uses xdg-shell configure and close, lacks global positioning
and client decorations, and opens a constrained initial size. It can
request fullscreen, maximize, restore or minimize. The compositor decides
whether to honor requests; minimized state has no equivalent reliable
report in this adapter. Output scale is integer, needs suitable protocol
versions, and the implementation rejects factors above 16.

Keyboard uses the current XKB keymap and repeat deadlines. Pointer and
touch rely on compositor seat capabilities. Committed text can come from XKB or text-input-v3. Composition depends on
text-input-v3 being built and exposed by the compositor.
Software submission uses shared memory, requires the current scaled
framebuffer dimensions, and can return busy until compositor release.

```cpp
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Wayland};
```

Check `WAYLAND_DISPLAY`, `XDG_RUNTIME_DIR` and compositor protocols if
open fails. A missing title bar can be normal; use the compositor’s close
shortcut. Run the native display check against Weston to isolate open and
presentation failures.
