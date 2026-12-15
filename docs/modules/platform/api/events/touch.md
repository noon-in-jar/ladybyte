# Touch

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::platform` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [touch guide](../../guide/touch.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `TouchCancelled`

Header `<ladybyte/platform/events.h>`.

Wayland, Android, UIKit and Web, plus synthetic recovery. Removes the contact and signals an abandoned gesture.

```{doxygenstruct} ladybyte::platform::TouchCancelled
:members:
```

## `TouchEnded`

Header `<ladybyte/platform/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Removes the contact from input state.

```{doxygenstruct} ladybyte::platform::TouchEnded
:members:
```

## `TouchMoved`

Header `<ladybyte/platform/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Updates an existing contact and can coalesce for that contact.

```{doxygenstruct} ladybyte::platform::TouchMoved
:members:
```

## `TouchStarted`

Header `<ladybyte/platform/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Creates or replaces a contact in the input snapshot.

```{doxygenstruct} ladybyte::platform::TouchStarted
:members:
```

## Observe a cancelled contact

Use the full event to retain the source device even when two devices report the same contact ID.

```cpp
using namespace ladybyte::platform;
auto abandoned = app.events().subscribe([id](const Event &event) {
    if (const auto *touch = event.get<TouchCancelled>();
        touch && event.metadata.window == id)
        std::cout << event.metadata.device << ':' << touch->contact << '\n';
});
```
