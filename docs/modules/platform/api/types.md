# Types

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

These aliases and value types carry Platform coordinates, identities and timing. Identity scope is local to the application or native source.

## `DeviceId`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::DeviceId
```

## `DisplayId`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::DisplayId
```

## `Insets`

Header `<ladybyte/app/events.h>`.

```{doxygenstruct} ladybyte::app::Insets
:members:
```

## `Nanoseconds`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::Nanoseconds
```

## `WindowId`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::WindowId
```

## `f32`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::f32
```

## `f64`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::f64
```

## `i64`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::i64
```

## `u64`

Header `<ladybyte/app/events.h>`.

```{doxygentypedef} ladybyte::app::u64
```

## Keep window and device IDs separate

Use both identities when retrieving a snapshot. The application owns the returned reference.

```cpp
ladybyte::app::WindowId window = id;
ladybyte::app::DeviceId keyboard = 0;
const auto &keys = app.input().state(window, keyboard).keys;
const bool space_held = keys.down.contains(44);
```
