# Text and composition

```{module-badge} platform
```

```{container} api-symbol-header
Platform · `ladybyte::app` · link `ladybyte::platform`
```

For dispatch timing, metadata and usage, see the [text input guide](../../guide/text-input.md) and the [backend matrix](../../compatibility.md).

During an Application frame, matching listeners receive events after state synchronization. Payloads can be published synthetically with window and device metadata. Only the motion and resize cases identified below can coalesce. Default prevention applies to supported close requests.

## `TextCompositionCancelled`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, Wayland with text-input-v3, and Web. Discard preedit for an interrupted composition.

```{doxygenstruct} ladybyte::app::TextCompositionCancelled
:members:
```

## `TextCompositionEnded`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, Wayland with text-input-v3, and Web. Clear the preedit after a completed composition.

```{doxygenstruct} ladybyte::app::TextCompositionEnded
:members:
```

## `TextCompositionStarted`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, Wayland with text-input-v3, and Web. Begin provisional input for that window.

```{doxygenstruct} ladybyte::app::TextCompositionStarted
:members:
```

## `TextCompositionUpdated`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, Wayland with text-input-v3, and Web. Replace provisional text with this UTF-8 update.

```{doxygenstruct} ladybyte::app::TextCompositionUpdated
:members:
```

## `TextInput`

Header `<ladybyte/app/events.h>`.

Win32, Cocoa, X11 with XIM, Wayland with XKB or text-input-v3, UIKit and Web. Deliver committed UTF-8 to the active editor.

```{doxygenstruct} ladybyte::app::TextInput
:members:
```

## Collect committed UTF-8

Keep the document buffer alive while the subscription can run.

```cpp
std::string committed;
auto text = app.events().subscribe<ladybyte::app::TextInput>(
    [&committed](const auto &event) { committed += event.text; },
    {.window = id});
```
