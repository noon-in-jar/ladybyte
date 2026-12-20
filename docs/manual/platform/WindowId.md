# WindowId

Identifies a window without owning it. Use the same context that created it.
A default value of zero represents no event target.

```cpp
auto created = context.createWindow({});
if (!created) return 1;
platform::WindowId saved = *created;
context.pollEvents();
if (auto* live = context.getWindow(saved)) {
  bool same = live->getId() == saved;
  auto parent = live->getParent();
}
```

IDs compare by their underlying unsigned value. Comparison cannot establish
liveness. Closing a parent expires every descendant ID. A destruction event
can still contain the former ID. See [Context](Context.md).

[API Reference](api:platform::WindowId)
