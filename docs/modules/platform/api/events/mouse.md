# Mouse

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [mouse guide](../../guide/mouse.md) and the [backend matrix](../../compatibility.md).

`Point` imports the [Graphics coordinate type](../../../graphics.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `Button`

Header `<ladybyte/platform/events.h>`.

```{doxygenenum} ladybyte::platform::Button
```

## `MouseButtonPressed`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Updates held buttons and the absolute pointer position.

```{doxygenstruct} ladybyte::platform::MouseButtonPressed
:members:
```

## `MouseButtonReleased`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web, plus synthetic recovery. Clears the held button and retains the event position.

```{doxygenstruct} ladybyte::platform::MouseButtonReleased
:members:
```

## `MouseCaptureLost`

Header `<ladybyte/platform/events.h>`.

Win32, Wayland and Web. Releases matching held mouse buttons after capture loss.

```{doxygenstruct} ladybyte::platform::MouseCaptureLost
:members:
```

## `MouseEntered`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Sets window hover.

```{doxygenstruct} ladybyte::platform::MouseEntered
:members:
```

## `MouseLeft`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Clears window hover.

```{doxygenstruct} ladybyte::platform::MouseLeft
:members:
```

## `MouseMoved`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Accumulates delta and updates absolute positions only for absolute events. Can coalesce within one relative mode.

```{doxygenstruct} ladybyte::platform::MouseMoved
:members:
```

## `MouseScrolled`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Accumulates deltas independently by unit. Can coalesce within one unit.

```{doxygenstruct} ladybyte::platform::MouseScrolled
:members:
```

## `ScrollUnit`

Header `<ladybyte/platform/events.h>`.

```{doxygenenum} ladybyte::platform::ScrollUnit
```

## Keep pixel and line scroll separate

This listener consumes only pixel scroll samples for the target window.

```cpp
using namespace ladybyte::platform;
double scroll_y = 0;
auto scroll = app.events().subscribe<MouseScrolled>(
    [&scroll_y](const MouseScrolled &event) {
        if (event.unit == ScrollUnit::Pixels)
            scroll_y += event.delta.y;
    },
    {.window = id});
```
