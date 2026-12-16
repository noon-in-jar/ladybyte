# Windows / Win32

Configure with `-DLADYBYTE_WINDOWING=ON` using a Windows SDK and a C++23
toolchain. The target links User32, Imm32 and Gdi32. Select
`WindowBackend::Win32` or Automatic. Create, pump and destroy on the main
UI thread. The desktop wait bridge combines the thread’s message queue
with a producer wake event.

The OS sends focus, visibility, move, size and DPI messages. The host chooses
DPI awareness, so interpret reported window units and pixels in that context.
Win32 supports native system close deferral. It implements show, hide,
minimize, maximize, restore, activate and window style changes. The
fullscreen command toggles a borderless monitor-sized window. Transparency
requests return false on Win32.

Keyboard, mouse, UTF-16 commits and IME composition use Win32 messages.
Set `config.rawMouse = true` for relative counts alongside pointer motion.
Registration applies at process scope. The adapter presents through GDI.
Check live size and handle unavailable DCs or failed submissions.

```cpp
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Win32,
                                    .rawMouse = true};
```

Use this config in [the desktop program](../examples/hello-window.md).
If input or scale differs across systems, check raw registration ownership
and the host DPI context before comparing coordinates.
