# Panel

A panel owns an ordered list of [elements](Element.md). It stacks children
vertically by default. Pass an orientation and a gap in logical units to
create a row. Imperative child attachment, removal and reordering are shared by SDL native, Web and the initial UIKit panel.

## Build a tree

Call `createElement<T>(args...)` on the parent. It forwards the arguments
to the constructor, attaches the child and returns a borrowed `T&`.
A [Toolbar](Toolbar.md) is a horizontal panel with the same creation API.

```cpp
ui::Context tree;
auto& column = tree.createElement<ui::Panel>();
auto& row = column.createElement<ui::Panel>(ui::Orientation::Horizontal, 8);
row.createElement<ui::Label>("Name");
auto& save = row.createElement<ui::Button>("Save");
save.setEnabled(false);
```

For a window with a [MenuBar](MenuBar.md), see the
[desktop recipe](../../cookbook/Desktop.md).

## Declarative C++ and LBX

Use `Panel(Label("Name"), Button("Save")).css("gap:8px")` with
`ladybyte::ui::declarative` in scope. The same description works in
SDL native, Web, UIKit and the initial AppKit backend:

```cpp
inline auto FormPanel() {
  return <Panel css="padding:12px;gap:8px">
    <Label>Name</Label>
    <Toolbar>
      <Button>Save</Button>
      <Button>Cancel</Button>
    </Toolbar>
  </Panel>;
}
```

The declarative Panel stacks vertically by default. Toolbar is a
horizontal row. Native `scrollable` and direct scrolling setters
are not part of the current portable builder; on Web, browser CSS
controls overflow.

## Responsive stacking direction

The shared imperative API `setOrientation(ui::Orientation::Horizontal)` or
`Vertical` reflows the same children. The LBX property
`orientation={axis}` uses this setter on every backend. See the reactive
[viewport example](Declarative.md#responsive-components). Changing direction
does not destroy the panel or its children.

## Move a subtree

```cpp
auto detached = column.remove(row);
auto& other = column.createElement<ui::Panel>();
other.add(std::move(detached));
```

Removal transfers ownership of a direct child and its descendants to the
caller. It returns null for a non-child. References stay valid while the
subtree lives. Defer removal until input dispatch finishes. Use `add` for
a detached, non-null element. It rejects cycles.

## Layout

Creating, adding or removing a child invalidates layout. Measurement combines
visible children and spacing. Arrangement respects [Box](Box.md). Overflow
clips by default. On SDL, enable [scrolling](Element.md) with
`setScrollable(true)` (both axes) or CSS. Scrollable panels automatically
show tracks only where content overflows. For example:

```cpp
return <Panel css="height:180px;overflow-x:hidden;overflow-y:auto;scrollbar-width:none">
  {rows}
</Panel>;
```

This hides the track but keeps vertical scrolling. Omit `scrollbar-width`
for automatic tracks, or use `thin` for narrower automatic tracks.

Use the document root selector for window-level scrolling, keeping the
workspace's layout style separate:

```css
:root {
  overflow-x: hidden;
  overflow-y: auto;
  scrollbar-width: auto;
  scrollbar-size: 16px;
}
.workspace { padding: 16px; gap: 8px; }
```

The SDL root scrollbar sits at the safe client edge of the window, not
inside the workspace padding. Its thickness is reserved before measuring
and wrapping the content, and the space is returned when the track no
longer overflows or is hidden. No scrollbar-specific workspace padding is
needed. The Ladybyte-specific `scrollbar-size` accepts positive pixel
lengths or `auto`; `scrollbar-width:none` still hides it. Nested panels
remain independently opt-in and their automatic tracks overlay their own
inner borders. Use
`overflow:hidden` to disable CSS-managed scrolling; explicit imperative
`setScrollable` settings take precedence. These CSS additions apply to
the SDL renderer; Web has the corresponding browser CSS, while general
UIKit and AppKit panel scrolling is separate. Panel text sits above the children.


AppKit projects native controls into independently sized child surfaces, margins and gaps. The root adapts to the resizable window safe area. Responsive media rules and general scrolling are not yet implemented. Apple runtime validation is pending.

[API Reference · ui::Panel](api:ui::Panel)


On AppKit the host measures native control intrinsic sizes and arranges
logical top-left frames within the window safe area. Non-expanding toolbars
and their native controls keep their natural height; expanding panels receive
available space. Content taller than the window can scroll vertically.
AppKit fits the root document to the actual clip-view width, measuring
wrapped text and flexible horizontal rows again when a native scrollbar
changes the usable width. It never creates horizontal document overflow to
satisfy an oversized root minimum. Explicit child minimum sizes wider than
their parent may still require an application-specific responsive layout.
Neither a large label nor a narrow panel constrains the window's horizontal resize.
