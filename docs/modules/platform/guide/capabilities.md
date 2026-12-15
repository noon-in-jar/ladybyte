# Capability queries

`capabilities(WindowBackend)` returns flags for a compiled explicit
backend. Automatic and unavailable choices return all false.
`Application::features(id)` queries a live window and accounts for native
wait setup and adapter-specific properties such as XIM, XI2 or Wayland seats.

For optional features, check live flags before enabling the UI, then handle
requests and presentation results individually. Features can change as a
seat or host surface becomes available. Capability flags lack separate
entries for runtime window commands, controller polling and presentation.
See the [capability reference](../api/capabilities.md) and [compatibility tables](../compatibility.md).

## Request a feature the current window advertises

On a managed window, use the result to tell the caller whether a keyboard request could be issued.

```cpp
bool request_text_focus(ladybyte::app::Application &app,
                        ladybyte::app::WindowId id) {
    return app.features(id).text && app.keyboardVisible(id, true);
}
```
