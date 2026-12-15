# Capabilities

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

Compiled flags describe potential features. Live flags depend on the open window, display server, host and wait integration.

## `PlatformCapabilities`

Header `<ladybyte/app/window.h>`.

```{doxygenstruct} ladybyte::app::PlatformCapabilities
:members:
```

## `capabilities`

Header `<ladybyte/app/window.h>`.

```{doxygenfunction} ladybyte::app::capabilities
```

## Check live composition support

Use live capabilities once the window opens. This prints the features available to the current editor.

```cpp
const auto features = app.features(id);
std::cout << "Text: " << features.text
          << ", composition: " << features.composition << '\n';
```
