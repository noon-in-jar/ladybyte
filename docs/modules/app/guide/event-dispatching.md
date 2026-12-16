# Dispatch and close policy

Subscribe on the owner thread. Store the move-only returned subscription.
Use `Filter` to match category, window and device. Dispatch orders Filter,
UI, Application and Game stages, then registration order within a stage.
A new listener begins receiving events on subsequent dispatch. Callback
arguments and context are borrowed for the invocation.

`markHandled()` records a decision. `stopPropagation()` stops delivery to
later listeners. On supported backends, `preventDefault()` suppresses a
cancellable close, independently of those propagation decisions. A manual
`close(id)` immediately releases the native resource. Subscribe to
`WindowDestroyed` when you need to react to actual teardown.

Dispatch synchronizes state first and rejects recursive routing. Publish
follow-up events and let a later batch deliver them. Avoid destroying the
application in a callback. See the [close and shutdown example](../../platform/examples/multiple-windows.md)
and [dispatcher API](../api/events/dispatcher.md).

## Cancel a close request

Keep the policy listener in scope. This veto applies where the backend permits close cancellation.

```cpp
using namespace ladybyte::app;
auto confirm_close = app.events().subscribe<WindowCloseRequested>(
    [](const WindowCloseRequested &, DispatchContext &decision) {
        decision.preventDefault();
    },
    {.stage = Stage::Filter, .window = id});
```
