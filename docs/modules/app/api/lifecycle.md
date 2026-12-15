# Lifecycle

```{container} api-symbol-header
App · `ladybyte::app` · link `ladybyte::app`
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
ladybyte::platform::Context platform;
Application app{platform};
if (!app.start() || !app.frame())
    return 1;
return app.lifecycle() == Lifecycle::running ? 0 : 2;
```
