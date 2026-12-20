# WindowUiHost

Bridges a borrowed platform window to an owned [UI context](../ui/Context.md). Use a standalone host when you already control polling.

## Example

```cpp
// context owns a live window identified by id.
auto* window = context.getWindow(id);
if (!window) return 1;
application::WindowUiHost host(*window);
host.ui().setRoot(std::make_unique<ui::Label>("Ready"));
context.pollEvents();
if (context.getWindow(host.id())) {
  auto painted = host.renderIfNeeded();
  if (!painted) return 1;
}
```

## Behavior and constraints

Keep the window alive during rendering. The host tracks scale and converts pointer coordinates to logical units. A clean frame returns false. A dirty frame records a list, renders and presents, returning true or a string error. Failure marks paint dirty for retry.

[API Reference · application::WindowUiHost](api:application::WindowUiHost)
