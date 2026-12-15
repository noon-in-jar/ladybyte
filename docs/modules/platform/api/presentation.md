# Presentation

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Submission is synchronous with respect to the caller’s borrowed bytes. See [buffer layout and recovery](../guide/presentation.md).

## `PixelBuffer`

Header `<ladybyte/app/window.h>`.

```{doxygenstruct} ladybyte::app::PixelBuffer
:members:
```

## `PixelFormat`

Header `<ladybyte/app/window.h>`.

```{doxygenenum} ladybyte::app::PixelFormat
```

## `Presentation`

Header `<ladybyte/app/window.h>`.

```{doxygenenum} ladybyte::app::Presentation
```

## Build and submit a CPU frame

```{literalinclude} ../../../../examples/platform/software-rendering.cpp
:language: cpp
```
