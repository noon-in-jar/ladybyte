# Window config

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

Creation settings are supplied to either opening API. [Window initialization](../guide/windows.md) explains validation and native host parameters.

## `WindowConfig`

Header `<ladybyte/platform/window.h>`.

```{doxygenstruct} ladybyte::platform::WindowConfig
:members:
```

## Specify a Headless surface size

Pass creation settings to an Application after `start()`.

```cpp
using namespace ladybyte::platform;
const WindowConfig config{
    .title = "Preview", .width = 320, .height = 200,
    .backend = WindowBackend::Headless,
};
const WindowId preview = app.open(config);
```
