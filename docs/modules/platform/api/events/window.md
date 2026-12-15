# Window

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [window state guide](../../guide/window-state.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `FramebufferResized`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Updates pixel dimensions and derives per-axis scale. Can coalesce.

```{doxygenstruct} ladybyte::app::FramebufferResized
:members:
```

## `WindowCloseRequested`

Header `<ladybyte/app/events.h>`.

Native close hooks on Win32, Cocoa, X11 and Wayland. Can be published synthetically for Headless. Only a cancellable managed close enables `preventDefault()`.

```{doxygenstruct} ladybyte::app::WindowCloseRequested
:members:
```

## `WindowCreated`

Header `<ladybyte/app/events.h>`.

Common managed open on all backends. It creates the initial snapshot from the requested logical dimensions.

```{doxygenstruct} ladybyte::app::WindowCreated
:members:
```

## `WindowDestroyed`

Header `<ladybyte/app/events.h>`.

Common managed close on all backends. It retires window and input state before listeners run.

```{doxygenstruct} ladybyte::app::WindowDestroyed
:members:
```

## `WindowFocused`

Header `<ladybyte/app/events.h>`.

All native adapters. Sets the window’s focus and activation flags.

```{doxygenstruct} ladybyte::app::WindowFocused
:members:
```

## `WindowMaximized`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11 and Wayland. Sets maximized and clears minimized.

```{doxygenstruct} ladybyte::app::WindowMaximized
:members:
```

## `WindowMinimized`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa and X11. Sets minimized and clears maximized.

```{doxygenstruct} ladybyte::app::WindowMinimized
:members:
```

## `WindowMoved`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa and X11. Updates desktop position in the adapter’s coordinate system.

```{doxygenstruct} ladybyte::app::WindowMoved
:members:
```

## `WindowPropertiesChanged`

Header `<ladybyte/app/events.h>`.

All native adapters report subsets. Each populated field replaces its corresponding observation without changing the others.

```{doxygenstruct} ladybyte::app::WindowPropertiesChanged
:members:
```

## `WindowResized`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Android, UIKit and Web. Updates logical dimensions and can coalesce.

```{doxygenstruct} ladybyte::app::WindowResized
:members:
```

## `WindowRestored`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11 and Wayland. Clears minimized and maximized.

```{doxygenstruct} ladybyte::app::WindowRestored
:members:
```

## `WindowScaleChanged`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, Wayland, Android, UIKit and Web. Updates the scalar and both per-axis ratios.

```{doxygenstruct} ladybyte::app::WindowScaleChanged
:members:
```

## `WindowUnfocused`

Header `<ladybyte/app/events.h>`.

All native adapters. Clears focus and activation; synthetic releases follow.

```{doxygenstruct} ladybyte::app::WindowUnfocused
:members:
```

## Read the configured size in a callback

Subscribe before stepping the managed window. The payload supplies logical client dimensions.

```cpp
auto resized = app.events().subscribe<ladybyte::app::WindowResized>(
    [](const auto &event) {
        std::cout << event.width << " x " << event.height << '\n';
    },
    {.window = id});
```
