# Application

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [lifecycle guide](../../guide/lifecycle.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `ApplicationActivated`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa and UIKit. Sets application activation.

```{doxygenstruct} ladybyte::app::ApplicationActivated
:members:
```

## `ApplicationDeactivated`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa and UIKit. Clears application activation and triggers input recovery.

```{doxygenstruct} ladybyte::app::ApplicationDeactivated
:members:
```

## `ApplicationEnteredBackground`

Header `<ladybyte/app/events.h>`.

Android, UIKit and Web. Clears foreground state for all managed windows and triggers input recovery.

```{doxygenstruct} ladybyte::app::ApplicationEnteredBackground
:members:
```

## `ApplicationEnteredForeground`

Header `<ladybyte/app/events.h>`.

Android, UIKit and Web. Sets application and window foreground state.

```{doxygenstruct} ladybyte::app::ApplicationEnteredForeground
:members:
```

## `ApplicationLowMemory`

Header `<ladybyte/app/events.h>`.

Android and UIKit. Applications can discard caches from a listener. No lifecycle change occurs.

```{doxygenstruct} ladybyte::app::ApplicationLowMemory
:members:
```

## `ApplicationQuitRequested`

Header `<ladybyte/app/events.h>`.

Win32 thread quit, Android activity destruction, or a programmatic request. Sets Stopping. The frame drains final events after closing windows.

```{doxygenstruct} ladybyte::app::ApplicationQuitRequested
:members:
```

## `ApplicationResumed`

Header `<ladybyte/app/events.h>`.

Android, UIKit and Web. Returns a Suspended application to Running and resets update timing.

```{doxygenstruct} ladybyte::app::ApplicationResumed
:members:
```

## `ApplicationStarted`

Header `<ladybyte/app/events.h>`.

Queued by `start()` on every backend. Transitions Initializing to Running before callbacks.

```{doxygenstruct} ladybyte::app::ApplicationStarted
:members:
```

## `ApplicationSuspended`

Header `<ladybyte/app/events.h>`.

Android, UIKit and Web. Pauses updates when the application is Running and triggers input recovery.

```{doxygenstruct} ladybyte::app::ApplicationSuspended
:members:
```

## Release caches on a memory warning

Keep the subscription and the cache alive while the Application routes events.

```cpp
std::vector<std::byte> cache(4096);
auto low_memory = app.events().subscribe<ladybyte::app::ApplicationLowMemory>(
    [&cache](const auto &) { std::vector<std::byte>{}.swap(cache); });
```
