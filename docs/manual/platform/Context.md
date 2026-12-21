# Context

Owns [windows](Window.md) and routes [platform events](PlatformEvent.md). Obtain a reference from [ContextManager](ContextManager.md).

With a live context, use `ladybyte::platform::clipboard` on the main thread.
`writeText` and `readText` exchange UTF-8. Use `writeData("image/png", bytes)`
and `readData("image/png")` for encoded PNGs or supply a custom MIME type.
Each write replaces the clipboard. Reads return owned copies and fail when
the requested data is unavailable.

## Example

```cpp
auto id = context.createWindow({});
if (!id) return 1;
context.pollEvents();
if (auto* window = context.getWindow(*id)) {
  window->requestClose();
  context.processWindowCloseRequests();
}
```

## Behavior and constraints

Polling one context drains the shared SDL queue for participating contexts. Recursive polling returns immediately. Closure follows delivery. A context or window listener can call `cancel()` on a
`WindowCloseRequestedEvent` during dispatch to suppress automatic removal for that
native request. This also applies to the close-only pump. Explicit `requestClose()`
and `destroyWindow()` calls remain independent. Use processWindowCloseRequests separately before consuming SDL events yourself. For explicit removal check `context.destroyWindow(*id)`. Destruction is deferred during callbacks. Parent destruction also invalidates all descendants.

[API Reference · platform::Context](api:platform::Context)
