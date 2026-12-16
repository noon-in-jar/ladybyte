# Window

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [window state guide](../../guide/window-state.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `FramebufferResized`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Updates pixel dimensions and derives per-axis scale. Can coalesce.

```{doxygenstruct} ladybyte::platform::FramebufferResized
:members:
```

## `WindowCloseRequested`

Header `<ladybyte/platform/events.h>`.

Native close hooks on Win32, Cocoa, X11 and Wayland. Can be published synthetically for Headless. Only a cancellable managed close enables `preventDefault()`.

```{doxygenstruct} ladybyte::platform::WindowCloseRequested
:members:
```

## `WindowCreated`

Header `<ladybyte/platform/events.h>`.

Common managed open on all backends. It creates the initial snapshot from the requested logical dimensions.

```{doxygenstruct} ladybyte::platform::WindowCreated
:members:
```

## `WindowDestroyed`

Header `<ladybyte/platform/events.h>`.

Common managed close on all backends. It retires window and input state before listeners run.

```{doxygenstruct} ladybyte::platform::WindowDestroyed
:members:
```

## `WindowFocused`

Header `<ladybyte/platform/events.h>`.

All native adapters. Sets the window’s focus and activation flags.

```{doxygenstruct} ladybyte::platform::WindowFocused
:members:
```

## `WindowMaximized`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11 and Wayland. Sets maximized and clears minimized.

```{doxygenstruct} ladybyte::platform::WindowMaximized
:members:
```

## `WindowMinimized`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa and X11. Sets minimized and clears maximized.

```{doxygenstruct} ladybyte::platform::WindowMinimized
:members:
```

## `WindowMoved`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa and X11. Updates desktop position in the adapter’s coordinate system.

```{doxygenstruct} ladybyte::platform::WindowMoved
:members:
```

## `WindowPropertiesChanged`

Header `<ladybyte/platform/events.h>`.

All native adapters report subsets. Each populated field replaces its corresponding observation without changing the others.

```{doxygenstruct} ladybyte::platform::WindowPropertiesChanged
:members:
```

## `WindowResized`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Android, UIKit and Web. Updates logical dimensions and can coalesce.

```{doxygenstruct} ladybyte::platform::WindowResized
:members:
```

## `WindowRestored`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11 and Wayland. Clears minimized and maximized.

```{doxygenstruct} ladybyte::platform::WindowRestored
:members:
```

## `WindowScaleChanged`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, Wayland, Android, UIKit and Web. Updates the scalar and both per-axis ratios.

```{doxygenstruct} ladybyte::platform::WindowScaleChanged
:members:
```

## `WindowUnfocused`

Header `<ladybyte/platform/events.h>`.

All native adapters. Clears focus and activation; synthetic releases follow.

```{doxygenstruct} ladybyte::platform::WindowUnfocused
:members:
```

## Read the configured size in a callback

Subscribe before stepping the managed window. The payload supplies logical client dimensions.

```cpp
auto resized = app.events().subscribe<ladybyte::platform::WindowResized>(
    [](const auto &event) {
        std::cout << event.width << " x " << event.height << '\n';
    },
    {.window = id});
```
