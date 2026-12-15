# Input

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Snapshots are grouped by window and device. See [input recovery and frame boundaries](../guide/events.md).

## `Buttons`

Header `<ladybyte/app/input.h>`.

```{doxygenstruct} ladybyte::app::Buttons
:members:
```

## `Input`

Header `<ladybyte/app/input.h>`.

```{doxygenclass} ladybyte::app::Input
:members:
```

## `InputState`

Header `<ladybyte/app/input.h>`.

```{doxygenstruct} ladybyte::app::InputState
:members:
```

## Check a key transition

Read the snapshot after `frame()` or inside the update callback.

```cpp
const auto &keyboard = app.input().state(id, 0);
if (keyboard.keys.pressed.contains(44))
    std::cout << "Space pressed in this frame\n";
```
