# Window

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

Owns one native or in-memory surface. Create, poll and destroy on the main UI thread. See [window commands](../guide/windows.md) for backend differences.

## `Window`

Header `<ladybyte/platform/window.h>`.

```{doxygenclass} ladybyte::platform::Window
:members:
```

## `WindowAction`

Header `<ladybyte/platform/window.h>`.

```{doxygenenum} ladybyte::platform::WindowAction
```

## `WindowBackend`

Header `<ladybyte/platform/window.h>`.

```{doxygenenum} ladybyte::platform::WindowBackend
```

## Open and poll a standalone window

```{literalinclude} ../../../../examples/platform/hello-window.cpp
:language: cpp
```
