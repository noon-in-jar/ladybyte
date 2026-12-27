# Portal

Portal, Popup/Popover and Dialog are available on SDL, Web, UIKit and AppKit. This page first describes the shared logical ownership and then the advanced SDL focus and destination APIs.

A [Portal](api:ui::Portal) is owned by its logical panel; on SDL it also derives from FocusScope.
The context presents it in the in-window overlay layer. The logical
parent owns the lifetime and remains the event and focus ancestor.
The parent skips its space during measurement and arrangement.
The context measures it against the viewport after ordinary layout.
Nested layers paint after their owners. Hit testing checks the layers in
reverse order. The logical parent's clip does not clip the portal.

```cpp
auto& floating = panel.createElement<ui::Portal>();
floating.setAnchorRect({80, 60, 0, 0});
floating.createElement<ui::Label>("Floating content");
```

With the declarative namespace in scope, use
`Portal(Label("Floating content")).anchorRect({80, 60, 0, 0})` or LBX.

```cpp
<Portal anchor={buttonRef} placement={Placement::Right}>
  <Label>Floating content</Label>
</Portal>
```

## Placement

Use logical context coordinates throughout. `globalToLocal` and
`localToGlobal` subtract and add the arranged origin. Setters named
`setX` correspond to builder calls and LBX attributes named `x`.

| Property | Behavior |
| --- | --- |
| `anchorRect` | Fixed rectangle, initially zero. |
| `anchor` | Resolver returning a live element or null. Takes precedence over the rectangle. Pass an ElementRef in a builder. Clear the resolver with `setAnchor({})`. |
| `placement` | Absolute starts at the rectangle origin. Center uses the viewport. Top, Bottom, Left and Right use an edge. Portal defaults to Absolute. |
| `alignment` | PlacementAlignment::Start, Center or End across an edge. Start means left for horizontal edges and top for vertical ones. |
| `offset` | Vec2 with cross-axis distance first and outward distance second. For Absolute and Center the pair means x and y. Defaults to zero. |
| `viewportPadding` | Uniform finite nonnegative inset, initially zero. Invalid padding throws std::invalid_argument. |
| `flip`, `fallbacks` | On main-axis overflow try the opposite edge or the supplied vector of Placement values. Choose the first fit, otherwise the least overflow. Disable flip to stay on the requested side. |
| `shift` | Enabled by default. Clamp the final position to the inset viewport. |
| `matchWidth`, `matchHeight` | Independently match anchor dimensions up to viewport limits. Both default off. |
| `fitAvailable` | Remeasure within the remaining space on the selected side. Off by default. Use scrollable content when space is tight. |

Ordinary layout, scrolling and resizing all update anchors. A hidden,
disabled, detached or missing target suppresses presentation at layout.
A plain Portal can resume when its anchor returns. A Popup closes.
Keep resolver captures valid and call `invalidateLayout()` when external
resolver data changes. Avoid circular dependencies between anchors.
Styles, scoped sheets and resource lookup follow the logical tree.

## Ordering and destinations

```cpp
tree.registerDestination("alerts", {.order = 20, .interactive = false});
auto& alert = panel.createElement<ui::Portal>();
alert.setDestination("alerts");
alert.setPriority(3);
alert.createElement<ui::Label>("Saved");
alert.bringToFront();
```

The empty name is the permanent default. Use `registerDestination` to
insert or replace a configuration, `destinations()` to inspect the map
and `removeDestination(name)` to erase a named entry. Removal returns
false for unknown names and the default. Missing names use the default
until registered again. The portal keeps its name and children.

Larger destination order and then larger `priority` paint later. Both
default to zero. Ties follow depth-first logical child order. Calling
`bringToFront()` on an attached portal raises it above unraised peers
across destinations. The latest raise wins. Setting priority clears
that raise. Descendants stay above their owners. Modal branches paint
above ordinary portals, with deeper modal branches taking precedence.
Hit testing reverses paint order. These rules are independent of CSS
and layout. Reordering keyed children changes the logical tie breaker.

`passThrough` skips pointer hits. `interactive=false` also excludes
focus, shortcuts and Escape. The destination can impose either restriction.
Both default to normal input. A modal keeps its barrier regardless of
its own destination policy. Use inherited [focus policies](FocusManager.md)
for traversal and [Popup](Popup.md) for dismissal. See the
[overlay recipes](../../cookbook/Overlays.md).


## Portable projection

The portable Portal uses its existing logical parent and retained children,
while presentation uses the browser top layer or a native host-overlay view.
The common placement, anchor, alignment, offset, viewport padding, flip,
shift, match size and fit options are retained. The portable API does not
implement named destinations, custom Canvas drawing, or SDL FocusScope
navigation policies; those options are SDL-specific. Focus entry and
restoration are handled by the platform adapter. Actual Apple SDK and
device behavior still require platform testing.
