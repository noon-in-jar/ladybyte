# Touch contacts

Track `TouchStarted`, `TouchMoved`, `TouchEnded` and `TouchCancelled`
using window, device and contact ID together. Use positions in the adapter’s
client coordinate space. Snapshots update an existing contact on move and
remove it on end or cancellation. Treat cancellation as an abandoned
gesture. Focus or surface loss can generate synthetic cancellation.

Seat, extension or host availability determines native delivery. Check
`features(id).touch`; the [input example](../examples/input-visualizer.md)
uses synthetic contacts and runs without those dependencies.

## Look up a contact within one device

Read after routing a frame. Use a device ID obtained from the event metadata.

```cpp
const auto &contacts = app.input().state(id, device).contacts;
if (const auto finger = contacts.find(contact); finger != contacts.end())
    std::cout << finger->second.x << ", " << finger->second.y << '\n';
```
