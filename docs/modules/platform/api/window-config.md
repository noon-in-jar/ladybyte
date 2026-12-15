# Window config

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Creation settings are supplied to either opening API. [Window initialization](../guide/windows.md) explains validation and native host parameters.

## `WindowConfig`

Header `<ladybyte/app/window.h>`.

```{doxygenstruct} ladybyte::app::WindowConfig
:members:
```

## Specify a Headless surface size

Pass creation settings to an Application after `start()`.

```cpp
using namespace ladybyte::app;
const WindowConfig config{
    .title = "Preview", .width = 320, .height = 200,
    .backend = WindowBackend::Headless,
};
const WindowId preview = app.open(config);
```
