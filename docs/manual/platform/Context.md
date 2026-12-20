# Context

Owns [windows](Window.md) and routes [platform events](PlatformEvent.md). Obtain a reference from [ContextManager](ContextManager.md).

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

Polling one context drains the shared SDL queue for participating contexts. Recursive polling returns immediately. Closure follows delivery. Use processWindowCloseRequests separately before consuming SDL events yourself. For explicit removal check `context.destroyWindow(*id)`. Destruction is deferred during callbacks. Parent destruction also invalidates all descendants.

[API Reference · platform::Context](api:platform::Context)
