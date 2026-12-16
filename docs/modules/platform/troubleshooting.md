# Troubleshooting Platform

| Symptom | Check |
| --- | --- |
| CMake cannot configure native Linux windowing | Install [Wayland](backends/wayland.md) or [X11](backends/x11.md) dependencies, or configure Headless. |
| Link fails with a missing target | Add LadyByte as a source dependency and use `ladybyte::platform`. Check `LADYBYTE_CORE_ONLY`. |
| Open returns false or zero | Validate dimensions and title, inspect backend choice, check display or mobile host handles, and call `start()` before managed open. |
| Open succeeds but snapshot is null | Dispatch the creation event with a frame. |
| Closing the last window leaves the loop running | Subscribe to destruction and publish an application quit request when your window policy is satisfied. |
| Worker publication is ignored | Inspect the publication result, check the owning application is stepping frames and retain the subscription. |
| Frame freezes with a browser or mobile host | Step from the host callback with timeout zero or register hosted execution. |
| Pointer or text is absent | Query live features, check source device, focus and host settings. Native Gamepad payload production is currently absent. |
| Colors or opacity are wrong | Check the byte order and straight versus premultiplied alpha in [Presentation](guide/presentation.md). |
| Presentation is busy or unavailable | Wait for redraw or surface recovery and re-query size and generation. |

Enable [Core logging](../logging.md) for initialization, wrong-thread, wait
and transition diagnostics. Compare queue statistics and `app.stats()`
to distinguish publication pressure from dispatch latency.

## Check startup and window creation independently

Run this in a desktop entry point. The separate errors tell you which operation failed.

```cpp
ladybyte::platform::Context platform;
ladybyte::app::Application app{platform};
if (!app.start()) {
    std::cerr << "Startup failed\n";
    return 1;
}
const auto id = app.open();
if (!id) {
    std::cerr << "Native window creation failed\n";
    return 2;
}
```
