# ContextManager

Owns one [Context](Context.md). Initialization acquires an SDL video reference. SDL3 is the only backend.

## Example

```cpp
platform::ContextManager manager;
if (!manager.initialize()) return 1;
auto* context = manager.getContext();
context->pollEvents();
manager.shutdown();
if (!manager.initialize(platform::Backend::SDL3)) return 1;
```

## Behavior and constraints

Initialize, use and destroy on the main thread. A second initialization without shutdown returns AlreadyInitialized. Before initialization and after shutdown the getter returns null. Shutdown invalidates borrowed pointers and releases video after windows. Process-wide SDL shutdown remains the caller’s responsibility.

[API Reference · platform::ContextManager](api:platform::ContextManager)
