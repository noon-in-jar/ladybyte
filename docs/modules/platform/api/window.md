# Window

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Owns one native or in-memory surface. Create, poll and destroy on the main UI thread. See [window commands](../guide/windows.md) for backend differences.

## `Window`

Header `<ladybyte/app/window.h>`.

```{doxygenclass} ladybyte::app::Window
:members:
```

## `WindowAction`

Header `<ladybyte/app/window.h>`.

```{doxygenenum} ladybyte::app::WindowAction
```

## `WindowBackend`

Header `<ladybyte/app/window.h>`.

```{doxygenenum} ladybyte::app::WindowBackend
```

## Open and poll a standalone window

```{literalinclude} ../../../../examples/platform/hello-window.cpp
:language: cpp
```
