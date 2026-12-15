# Lifecycle

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Lifecycle controls frame updates and teardown. See the [transition table](../guide/lifecycle.md).

## `Lifecycle`

Header `<ladybyte/app/application.h>`.

```{doxygenenum} ladybyte::app::Lifecycle
```

## Step through startup

A zero-timeout frame dispatches the startup event without waiting for input.

```cpp
using namespace ladybyte::app;
Application app;
if (!app.start() || !app.frame())
    return 1;
return app.lifecycle() == Lifecycle::running ? 0 : 2;
```
