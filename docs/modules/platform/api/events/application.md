# Application

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [lifecycle guide](../../guide/lifecycle.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `ApplicationActivated`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa and UIKit. Sets application activation.

```{doxygenstruct} ladybyte::platform::ApplicationActivated
:members:
```

## `ApplicationDeactivated`

Header `<ladybyte/platform/events.h>`.

Win32, Cocoa and UIKit. Clears application activation and triggers input recovery.

```{doxygenstruct} ladybyte::platform::ApplicationDeactivated
:members:
```

## `ApplicationEnteredBackground`

Header `<ladybyte/platform/events.h>`.

Android, UIKit and Web. Clears foreground state for all managed windows and triggers input recovery.

```{doxygenstruct} ladybyte::platform::ApplicationEnteredBackground
:members:
```

## `ApplicationEnteredForeground`

Header `<ladybyte/platform/events.h>`.

Android, UIKit and Web. Sets application and window foreground state.

```{doxygenstruct} ladybyte::platform::ApplicationEnteredForeground
:members:
```

## `ApplicationLowMemory`

Header `<ladybyte/platform/events.h>`.

Android and UIKit. Applications can discard caches from a listener. No lifecycle change occurs.

```{doxygenstruct} ladybyte::platform::ApplicationLowMemory
:members:
```

## `ApplicationQuitRequested`

Header `<ladybyte/platform/events.h>`.

Win32 thread quit, Android activity destruction, or a programmatic request. Sets Stopping. The frame drains final events after closing windows.

```{doxygenstruct} ladybyte::platform::ApplicationQuitRequested
:members:
```

## `ApplicationResumed`

Header `<ladybyte/platform/events.h>`.

Android, UIKit and Web. Returns a Suspended application to Running and resets update timing.

```{doxygenstruct} ladybyte::platform::ApplicationResumed
:members:
```

## `ApplicationStarted`

Header `<ladybyte/platform/events.h>`.

Queued by `start()` on every backend. Transitions Initializing to Running before callbacks.

```{doxygenstruct} ladybyte::platform::ApplicationStarted
:members:
```

## `ApplicationSuspended`

Header `<ladybyte/platform/events.h>`.

Android, UIKit and Web. Pauses updates when the application is Running and triggers input recovery.

```{doxygenstruct} ladybyte::platform::ApplicationSuspended
:members:
```

## Release caches on a memory warning

Keep the subscription and the cache alive while the Application routes events.

```cpp
std::vector<std::byte> cache(4096);
auto low_memory = app.events().subscribe<ladybyte::platform::ApplicationLowMemory>(
    [&cache](const auto &) { std::vector<std::byte>{}.swap(cache); });
```
