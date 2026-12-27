# ScrollBar

[ScrollBar](api:ui::ScrollBar) reads the position and limits of its
scrollable parent [Panel](Panel.md). It has no independent scroll state.
SDL native-only; Web uses CSS overflow and browser scrollbars.

SDL panels that opt into scrolling automatically show tracks on overflowing
axes, without adding child widgets. A root panel's track is anchored to the
window's safe client edge, independently of content padding. The window
reserves that track's thickness before measuring content; no extra CSS
padding is necessary. A nested panel's automatic track is an overlay
anchored inside its own border. Use a manual ScrollBar
when you want a custom track or reserved gutter. A manual track takes
precedence over the automatic one on its axis, even when manually hidden. Set
`scrollbar-width:none` on the parent panel to suppress both kinds of
track while retaining scrolling and releases the root gutter.
`scrollbar-width:thin` sets automatic tracks to six logical units;
`scrollbar-size:16px` overrides the automatic thickness on both axes.
Use `scrollbar-size:auto` to restore the normal (12) or thin (6) default.
`scrollbar-width:none` wins regardless of custom size. Manual tracks
keep their authored size and overlay/gutter settings.

```cpp
panel.setScrollable(true);
auto& bar = panel.createElement<ui::ScrollBar>(ui::Orientation::Vertical);
bar.setOverlay(true);
```

Use `Panel(Label("Content"), ScrollBar()).scrollable(true)` or LBX.

```cpp
<Panel scrollable css="height:120px">
  {rows}
  <ScrollBar />
  <ScrollBar orientation={ladybyte::ui::Orientation::Horizontal} overlay />
</Panel>
```

Use one track per axis. The default vertical track reserves 12 logical
units on the right. Horizontal tracks appear at the bottom. Set width
or height respectively to change the thickness. The track is excluded
from flow and disappears when the content fits. Drag the thumb or press
the track to page. Arrow keys, Page Up, Page Down, Home and End operate
on a focused bar. Wheel events bubble at the scroll limit.

After layout call `panel.scrollTo(offset)` or `child.scrollIntoView()`.
Offsets are clamped again when the viewport or content changes.
