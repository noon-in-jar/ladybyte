# Capabilities

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

## Platform-wide queries

Include `<ladybyte/platform/capabilities.h>` for the types or
`<ladybyte/platform/context.h>` for the Context API. Create a Context and
check `is_initialized()` before querying live support. An uninitialized
Context reports `Unsupported` for every capability.

```cpp
using namespace ladybyte::platform;

Context context;
if (context.is_initialized()) {
    const auto fullscreen = context.get_capability(PlatformCapability::WindowFullscreen);
    if ((fullscreen.requirements & CapabilityRequirement::UserActivation) !=
        CapabilityRequirement::None) {
        // Offer fullscreen through a user gesture.
    }
}
```

- `Context::supports()` accepts `Partial` or `Supported`.
- `Context::fully_supports()` accepts only `Supported`.
- `Context::get_capability()` returns the support level and prerequisite flags.
- `Context::get_capabilities()` copies the current registry into a read-only
  snapshot with `get()`, `supports()`, and `fully_supports()`.
- `Context::compiled_capabilities()` returns the potential support of the
  compiled adapters before checking native services.

Query the live Context on its platform thread. Lookups and copies allocate
no memory and perform no native operations. A copied snapshot can be read
independently of the Context and keeps its captured values after updates
or shutdown. `PlatformCapability::Count` and invalid enum values always
return the default record.

Capability support describes an available Ladybyte adapter path. It gives
no information about which hardware is attached, whether a permission has
been granted, or whether the current host, window, focus or gesture can
satisfy an operation. Check those conditions separately where relevant and
handle each operation's result. `Partial` covers limited implementations
such as observation-only support or hosted paths that require a specific
integration. Flags describe prerequisites even if they are currently met.

Linux uses Wayland for display enumeration when it has a valid native snapshot,
and uses X11 when Wayland is unavailable or has not produced a valid snapshot.
Display enumeration and hotplug capability levels follow that authoritative
source; the secondary connection cannot upgrade them. Other window and input
capabilities may still be contributed by both connections. Detection uses the
shared connections at startup and updates when authority changes, a connection
is lost, or relevant Wayland registry changes are processed. Browser detection checks the page at Context
initialization and native window creation. Android and UIKit describe the
compiled hosted paths. Their native host objects are supplied when a window
opens. Headless exposes synthetic window behavior through the window API
and reports no native platform capabilities.

```{doxygenenum} ladybyte::platform::PlatformCapability
```

```{doxygenenum} ladybyte::platform::CapabilitySupport
```

```{doxygenenum} ladybyte::platform::CapabilityRequirement
```

```{doxygenstruct} ladybyte::platform::CapabilityInfo
:members:
```

```{doxygenclass} ladybyte::platform::PlatformCapabilitySnapshot
:members:
```

```{doxygenfunction} ladybyte::platform::operator|
```

```{doxygenfunction} ladybyte::platform::operator&
```

```{doxygenfunction} ladybyte::platform::operator|=
```

```{doxygenfunction} ladybyte::platform::operator&=
```

## Window feature flags

Header `<ladybyte/platform/window.h>`. Use `capabilities(WindowBackend)` for
compiled window flags and `Window::features()` or `app.features(id)` for
the live window's flags.

```{doxygenstruct} ladybyte::platform::PlatformCapabilities
:members:
```

```{doxygenfunction} ladybyte::platform::capabilities
```

```cpp
const auto features = app.features(id);
std::cout << "Text: " << features.text
          << ", composition: " << features.composition << '\n';
```
