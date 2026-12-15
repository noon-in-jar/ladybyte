# Mouse

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [mouse guide](../../guide/mouse.md) and the [backend matrix](../../compatibility.md).

`Point` imports the [Graphics coordinate type](../../../graphics.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `Button`

Header `<ladybyte/app/events.h>`.

```{doxygenenum} ladybyte::app::Button
```

## `MouseButtonPressed`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Updates held buttons and the absolute pointer position.

```{doxygenstruct} ladybyte::app::MouseButtonPressed
:members:
```

## `MouseButtonReleased`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web, plus synthetic recovery. Clears the held button and retains the event position.

```{doxygenstruct} ladybyte::app::MouseButtonReleased
:members:
```

## `MouseCaptureLost`

Header `<ladybyte/app/events.h>`.

Win32, Wayland and Web. Releases matching held mouse buttons after capture loss.

```{doxygenstruct} ladybyte::app::MouseCaptureLost
:members:
```

## `MouseEntered`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Sets window hover.

```{doxygenstruct} ladybyte::app::MouseEntered
:members:
```

## `MouseLeft`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Clears window hover.

```{doxygenstruct} ladybyte::app::MouseLeft
:members:
```

## `MouseMoved`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Accumulates delta and updates absolute positions only for absolute events. Can coalesce within one relative mode.

```{doxygenstruct} ladybyte::app::MouseMoved
:members:
```

## `MouseScrolled`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland and Web. Accumulates deltas independently by unit. Can coalesce within one unit.

```{doxygenstruct} ladybyte::app::MouseScrolled
:members:
```

## `ScrollUnit`

Header `<ladybyte/app/events.h>`.

```{doxygenenum} ladybyte::app::ScrollUnit
```

## Keep pixel and line scroll separate

This listener consumes only pixel scroll samples for the target window.

```cpp
using namespace ladybyte::app;
double scroll_y = 0;
auto scroll = app.events().subscribe<MouseScrolled>(
    [&scroll_y](const MouseScrolled &event) {
        if (event.unit == ScrollUnit::Pixels)
            scroll_y += event.delta.y;
    },
    {.window = id});
```
