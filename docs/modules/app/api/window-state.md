# Window state

```{container} api-symbol-header
App · `ladybyte::app` · link `ladybyte::app`
```

Snapshots reflect dispatched observations. Consult [state provenance](../guide/window-state.md) before treating a flag as a native capability.

## `WindowState`

Header `<ladybyte/app/application.h>`.

App exposes the [Platform window snapshot](../../platform/api/window-state.md) as `app::WindowState`.

## Copy a dispatched snapshot

Read after a successful frame. The copy survives removal of the window’s borrowed state.

```cpp
if (const auto *state = app.window(id)) {
    const auto snapshot = *state;
    std::cout << snapshot.pixelWidth << " x " << snapshot.pixelHeight << '\n';
}
```
