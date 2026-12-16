# Surface

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [presentation guide](../../guide/presentation.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `SurfaceCreated`

Header `<ladybyte/platform/events.h>`.

Common managed open for an available surface, and Android on native recreation. Marks the drawable available and increments generation on a transition.

```{doxygenstruct} ladybyte::platform::SurfaceCreated
:members:
```

## `SurfaceDestroyed`

Header `<ladybyte/platform/events.h>`.

Common managed close for an available surface, and Android on native loss. Clears availability and hover and triggers input recovery.

```{doxygenstruct} ladybyte::platform::SurfaceDestroyed
:members:
```

## `SurfaceResized`

Header `<ladybyte/platform/events.h>`.

Android and UIKit. Updates framebuffer geometry and per-axis scale.

```{doxygenstruct} ladybyte::platform::SurfaceResized
:members:
```

## Invalidate a drawable when the surface is lost

Use the surface loss notification before the next presentation attempt.

```cpp
std::vector<std::uint32_t> pixels;
auto lost = app.events().subscribe<ladybyte::platform::SurfaceDestroyed>(
    [&pixels](const auto &) { pixels.clear(); }, {.window = id});
```
