# Keyboard input

Use `KeyPressed`, `KeyReleased` and `KeyRepeated` from
`<ladybyte/app/events.h>`. Common physical positions use USB HID keyboard
identities, for example 44 for Space and 41 for Escape. Unmapped physical
values and logical key values can depend on the adapter. Modifier masks
contain `Modifier` bits. Bind shortcuts using the identity appropriate
to the interaction and consume committed text through [Text input](text-input.md).

A repeat updates the snapshot modifier mask without creating a new press
transition. A focus loss can deliver synthetic releases whose logical
and modifier fields are zero-initialized. Check `features(id).keyboard`
and use the event’s window and device when reading [snapshots](../api/input.md).

## Track repeat samples separately

Subscribe on the owner thread and keep the returned handle alive.

```cpp
unsigned space_repeats = 0;
auto repeats = app.events().subscribe<ladybyte::app::KeyRepeated>(
    [&space_repeats](const auto &key) {
        if (key.physical == 44)
            ++space_repeats;
    },
    {.window = id});
```
