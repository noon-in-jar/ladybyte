# Touch

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [touch guide](../../guide/touch.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `TouchCancelled`

Header `<ladybyte/app/events.h>`.

Wayland, Android, UIKit and Web, plus synthetic recovery. Removes the contact and signals an abandoned gesture.

```{doxygenstruct} ladybyte::app::TouchCancelled
:members:
```

## `TouchEnded`

Header `<ladybyte/app/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Removes the contact from input state.

```{doxygenstruct} ladybyte::app::TouchEnded
:members:
```

## `TouchMoved`

Header `<ladybyte/app/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Updates an existing contact and can coalesce for that contact.

```{doxygenstruct} ladybyte::app::TouchMoved
:members:
```

## `TouchStarted`

Header `<ladybyte/app/events.h>`.

X11 with XI2, Wayland, Android, UIKit and Web. Creates or replaces a contact in the input snapshot.

```{doxygenstruct} ladybyte::app::TouchStarted
:members:
```

## Observe a cancelled contact

Use the full event to retain the source device even when two devices report the same contact ID.

```cpp
using namespace ladybyte::app;
auto abandoned = app.events().subscribe([id](const Event &event) {
    if (const auto *touch = event.get<TouchCancelled>();
        touch && event.metadata.window == id)
        std::cout << event.metadata.device << ':' << touch->contact << '\n';
});
```
