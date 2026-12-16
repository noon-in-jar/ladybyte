# Headless

Every non-Core-only build includes Headless. Configure
`-DLADYBYTE_WINDOWING=OFF` to omit the native SDK and display dependencies.
Open explicitly on the main application thread and drive with `frame()`
or a desktop-style loop. Use zero timeouts for deterministic tests.

```cpp
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Headless};
```

Independent in-memory windows support synthetic events and managed close
cancellation. Logical and pixel sizes initially match the requested size,
and scale starts at one. Use the publisher to simulate lifecycle, input,
properties or a surface transition. No native input, text editor, runtime
window commands or hosted driver is supplied by Headless. Capabilities
report blocking queue waits and close cancellation.

Software submission copies the most recent frame to backend-owned storage.
Check `framebuffer()` after successful presentation and re-query after
replacement or close. If a display-free test fails at open, check explicit
backend selection and [creation limits](../guide/windows.md). See the
[headless test](../examples/headless-testing.md).
