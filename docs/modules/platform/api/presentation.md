# Presentation

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

Submission is synchronous with respect to the caller’s borrowed bytes. See [buffer layout and recovery](../guide/presentation.md).

## `PixelBuffer`

Header `<ladybyte/platform/window.h>`.

```{doxygenstruct} ladybyte::platform::PixelBuffer
:members:
```

## `PixelFormat`

Header `<ladybyte/platform/window.h>`.

```{doxygenenum} ladybyte::platform::PixelFormat
```

## `Presentation`

Header `<ladybyte/platform/window.h>`.

```{doxygenenum} ladybyte::platform::Presentation
```

## Build and submit a CPU frame

```{literalinclude} ../../../../examples/platform/software-rendering.cpp
:language: cpp
```
