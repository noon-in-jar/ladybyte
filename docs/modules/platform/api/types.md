# Types

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

These aliases and value types carry Platform coordinates, identities and timing. Runtime identity values are process-local.

## `DeviceId`

Header `<ladybyte/platform/identity.h>`.

```{doxygentypedef} ladybyte::platform::DeviceId
```

## `DisplayId`

Header `<ladybyte/platform/identity.h>`.

```{doxygentypedef} ladybyte::platform::DisplayId
```

## `Insets`

Header `<ladybyte/platform/identity.h>`.

```{doxygenstruct} ladybyte::platform::Insets
:members:
```

## `Nanoseconds`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::Nanoseconds
```

## `WindowId`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::WindowId
```

## `f32`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::f32
```

## `f64`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::f64
```

## `i64`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::i64
```

## `u64`

Header `<ladybyte/platform/events.h>`.

```{doxygentypedef} ladybyte::platform::u64
```

## Keep window and device IDs separate

Use both identities when retrieving a snapshot. The application owns the returned reference.

```cpp
ladybyte::platform::WindowId window = id;
ladybyte::platform::DeviceId keyboard{};
const auto &keys = app.input().state(window, keyboard).keys;
const bool space_held = keys.down.contains(44);
```
