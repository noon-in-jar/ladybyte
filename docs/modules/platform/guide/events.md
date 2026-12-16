# App input snapshots

For direct Platform consumption, see [the Context event loop](event-loop.md).

Include `<ladybyte/app/events.h>` and link Platform. A Platform event owns a
variant payload and metadata carrying window, device, synthetic marker,
monotonic timestamp and queue sequence. Read the active payload with
`get<T>()` or subscribe by type. The queue stamps missing times and assigns
sequence values. Synthetic recovery is dispatched inline and reuses the
trigger’s timestamp and sequence.

Use callbacks for individual transitions, including order and repetitions.
Use `app.input().state(window, device)` after routing for a frame view.
`down` holds current controls, `previous` holds frame-start controls, and
`pressed` and `released` capture transitions. A press and release in the
same frame appear in both sets. Movement and scroll reset at frame start.

Focus loss, surface loss and destruction clear affected controls. Suspension,
deactivation and backgrounding affect all targets. Mouse capture loss
releases pointer buttons for the affected target. Gamepad disconnection
clears matching device states. Recovery releases and contact cancellations
reach listeners after the triggering event, with input already synchronized.

Opening uses Core’s queue with Platform’s optional tail coalescer. Pass
`Application(context, true)` to merge adjacent compatible mouse motion, scroll,
touch moves, logical resizes and framebuffer resizes. Identities, synthetic
flag and payload type must match. Relative mode, scroll unit or contact ID
must also match where applicable. Motion and scroll accumulate deltas.
Other supported merges retain the latest sample. See [the Core event guide](../../events.md)
and [event payloads](../api/events/index.md).

In the current implementation snapshot lookup uses an ordered map keyed
by window and device, and loss handling can walk multiple stored targets.
Limit unrelated or transient device IDs when producing synthetic input.

## Compare a transition with held state

After routing a frame, a key can appear in both transition sets if it was pressed and released within the batch.

```cpp
const auto &keys = app.input().state(id, 0).keys;
if (keys.pressed.contains(44) && keys.released.contains(44))
    std::cout << "Space tapped within this frame\n";
```
