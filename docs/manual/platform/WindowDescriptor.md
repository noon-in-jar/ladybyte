# WindowDescriptor

Supplies creation options to [Context](Context.md) or Application. Defaults request a visible decorated 800 × 600 normal window titled Ladybyte, resizable and high density, without a parent or modality.

## Example

```cpp
platform::WindowDescriptor normal{};
platform::WindowDescriptor tool{.title = "Inspector", .width = 400, .height = 300,
  .role = platform::WindowRole::Utility, .parent = parentId,
  .resizeable = false, .decorated = false, .visible = false,
  .modal = true, .highPixelDensity = false};
platform::WindowDescriptor popup{.role = platform::WindowRole::Popup,
  .parent = parentId};
```

## Behavior and constraints

Use a title without embedded NULs, positive dimensions and the exact spelling `resizeable`. Modal and popup requests require a live parent in the same context. Popups use the interactive menu role and cannot be modal. Native acceptance depends on the driver. See [WindowDecoration](WindowDecoration.md) for runtime changes.

[API Reference · platform::WindowDescriptor](api:platform::WindowDescriptor)
