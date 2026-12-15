# Application

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Owns native windows, routing, input and scheduled work on the main UI thread. Keep the object alive for hosted callbacks. See the [application guide](../guide/application.md) for initialization and shutdown.

## `Application`

Header `<ladybyte/app/application.h>`.

```{doxygenclass} ladybyte::app::Application
:members:
```

## `DispatchStats`

Header `<ladybyte/app/application.h>`.

```{doxygenstruct} ladybyte::app::DispatchStats
:members:
```

## Start and stop the application

```{literalinclude} ../../../../examples/platform/hello-application.cpp
:language: cpp
```
