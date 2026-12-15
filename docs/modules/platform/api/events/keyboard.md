# Keyboard

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [keyboard guide](../../guide/keyboard.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `KeyPressed`

Header `<ladybyte/app/events.h>`.

All native adapters when the keyboard source is available. Updates held keys and modifiers.

```{doxygenstruct} ladybyte::app::KeyPressed
:members:
```

## `KeyReleased`

Header `<ladybyte/app/events.h>`.

All native adapters, with synthetic recovery on input loss. Clears the held physical key and updates modifiers.

```{doxygenstruct} ladybyte::app::KeyReleased
:members:
```

## `KeyRepeated`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11, Wayland, Android and Web. Updates modifiers without a new press transition.

```{doxygenstruct} ladybyte::app::KeyRepeated
:members:
```

## `KeyboardLayoutChanged`

Header `<ladybyte/app/events.h>`.

Win32, X11 and Wayland. A mapping notification with no snapshot transition.

```{doxygenstruct} ladybyte::app::KeyboardLayoutChanged
:members:
```

## `Modifier`

Header `<ladybyte/app/events.h>`.

```{doxygenenum} ladybyte::app::Modifier
```

## Match a modifier and a physical key

Use physical positions for a shortcut that follows the key location.

```cpp
using namespace ladybyte::app;
auto quit = app.events().subscribe<KeyPressed>(
    [queue = app.publisher()](const KeyPressed &key) {
        constexpr auto control = static_cast<unsigned>(Modifier::Control);
        if (key.physical == 20 && (key.modifiers & control) != 0)
            queue->publish({ApplicationQuitRequested{}});
    },
    {.window = id});
```
