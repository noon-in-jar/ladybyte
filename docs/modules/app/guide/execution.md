# Execution and elapsed time

Choose `Execution::continuous` for ongoing simulation or animation and
provide your own pacing when needed. Choose `Execution::eventDriven` for
a tool that sleeps until input, publication, a deadline or its idle timeout.
Both modes can wait during suspension. Desktop loops return true on normal
termination. A failed frame can return false with the application still live.

Web, iOS and Android provide hosted drivers. `Execution::host` registers a
callback and returns immediately. Keep the application alive in host-owned
storage. A host that already owns a scheduler can call `frame(update)` with
a zero timeout. Avoid blocking on a hosted backend.

`Update` receives monotonic elapsed seconds as `float`. The time sample
comes after routing and before due work. Startup seeds the baseline, and
resume resets it. Large elapsed values can follow an idle wait. Apply your
own timestep policy when simulating. See [frame order](../architecture/state-management.md)
and the [continuous example](../../platform/examples/software-rendering.md).

Update, dispatch and scheduled callbacks execute synchronously on the owner
thread. The frame guard rejects recursive frame or run calls. Client callback
exceptions can propagate through frame and run calls; handle failures inside
callbacks, especially across a native callback boundary.

## Drive a frame from an existing host callback

Call this function from a host callback on the application thread after startup. Stop calling it when the application terminates.

```cpp
bool step(ladybyte::app::Application &app, float &elapsed) {
    return app.frame([&elapsed](float seconds) { elapsed += seconds; });
}
```
