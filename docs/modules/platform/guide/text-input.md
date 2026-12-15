# Text input and composition

Insert UTF-8 from `TextInput`. Keep `TextCompositionUpdated::text` as
provisional preedit. A composition can start, update, finish or cancel.
Clear preedit on end or cancellation and insert committed text only on a
commit event. Key transitions still serve shortcuts and controls.

Check `features(id).text` and `composition` separately. On supported hosts,
`keyboardVisible(id, true)` requests a virtual keyboard or text focus.
It reports whether the request could be issued. Keyboard visibility,
composition and native policy vary by host. See the [text payloads](../api/events/text.md)
and [backend matrix](../compatibility.md).

## Track preedit and committed text independently

Retain the subscriptions on the application thread. On focus loss or editor teardown, clear any preedit kept by the editor.

```cpp
using namespace ladybyte::app;
std::string preedit, document;
auto edit = app.events().subscribe<TextCompositionUpdated>(
    [&](const auto &event) { preedit = event.text; }, {.window = id});
auto accept = app.events().subscribe<TextInput>(
    [&](const auto &event) { document += event.text; }, {.window = id});
auto end = app.events().subscribe<TextCompositionEnded>(
    [&](const auto &) { preedit.clear(); }, {.window = id});
auto cancel = app.events().subscribe<TextCompositionCancelled>(
    [&](const auto &) { preedit.clear(); }, {.window = id});
```
