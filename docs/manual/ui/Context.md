# Context

Owns a root element, text engine and [focus manager](FocusManager.md). Hover and capture targets are borrowed. A [WindowUiHost](../application/WindowUiHost.md) supplies one or you can drive it directly.

For reactive trees, see [declarative UI](Declarative.md).

For Web, UIKit and AppKit, the platform owns rendering and input and supplies the
portable Context. The same `createElement`, `setRoot`, context-bound
declarative mount and `update` APIs manage one active root. Native drawing,
focus scopes and manual pointer routing below describe the SDL backend,
not the portable projection. See [iOS applications](../application/Projects.md)
for the UIKit subset.

## Example

```cpp
ui::Context tree;
tree.resize({640, 480});
auto& root = tree.createElement<ui::Panel>();
root.createElement<ui::Button>("Open");
if (tree.needsLayout()) tree.layout();
bool used = tree.dispatchEvent(ui::Input{ui::Action::Down, {4, 4}});
graphics::DisplayList list;
graphics::Canvas canvas(list);
if (tree.needsRedraw()) tree.paint(canvas);
```

Use [UI styles](Styles.md) for per-tree CSS and [overlays](Overlay.md) for popups and modal dialogs.

## Reading direction

`Context::setDirection(ui::Direction::RightToLeft)` changes the default
inline reading direction of the mounted document; `LeftToRight` is the
default. Set it before mounting or change it at runtime. Horizontal panels
arrange the same children from right to left in RTL, without reversing
their logical identity or event order. Vertical panels continue top to
bottom; their horizontal Start/End alignment follows direction. Physical
left/right margins and padding stay physical.

```cpp
ui::Context context;
context.setDirection(ui::Direction::RightToLeft);
auto& row = context.createElement<ui::Panel>(ui::Orientation::Horizontal);
row.createElement<ui::Button>("1");
row.createElement<ui::Button>("2");
row.createElement<ui::Button>("3");
// Visible left to right: 3 2 1.
```

A subtree can specify `element.setDirection(ui::Direction::LeftToRight)`
or clear the presentation override with `element.setDirection(std::nullopt)`.
Author CSS `direction: ltr` / `direction: rtl` overrides that presentation
value on the same element. Descendants inherit the computed direction.
`:root { direction: rtl; }` and CSS custom values such as
`direction: var(--app-direction, ltr)` are supported. `initial` selects LTR;
`inherit` and `unset` follow the parent. The browser uses its native `dir`
attribute and CSS cascade; UIKit projects semantic direction, AppKit mirrors
its native frame layout, and SDL mirrors panel layout.

The Context direction is a layout default, not a forced language for
editable text or labels. Without any explicit direction, Label, TextInput
and TextArea detect a paragraph's direction from its first strong
directional character. An English paragraph starts on the left and a
Hebrew or Arabic paragraph on the right, even when the application locale
uses the opposite direction. A hard paragraph break may change direction;
soft wrapping must retain the paragraph direction. Whole text with no strong
direction falls back to the Context layout direction in SDL and Web; native
text engines retain their own neutral-only fallback rules for paragraphs
surrounded by strongly directed text (Pango uses adjacent paragraphs and
browser plaintext bidi uses the Unicode default LTR). Apple native text
controls use their native natural writing behavior; verify alignment and
input composition on the target device.

Explicit widget or inherited author CSS direction replaces content
detection. Clear an explicit direction to resume automatic behavior.
The underlying text remains in logical Unicode order: never reverse strings
or insert direction marker characters to fake alignment. Text editing
uses native/Pango caret, selection, hit-testing and IME behavior.

To follow a Translator automatically on platforms with the optional
localization module, retain the connection from `declarative::bindDirection`.
The binding also propagates the Translator's content language, including
changes that do not alter direction. Use `Context::setLanguage("en-US")`
without localization, or override a widget with `setLanguage("fa-IR")`
(`std::nullopt` restores inheritance). See [language selectors](Styles.md#language-selectors)
and [localization](../localization/Localization.md). Manual direction works
independently of localization.

This foundation does not add Flexbox, Grid, CSS logical box properties,
a vertical writing mode, native RTL popup/scrollbar placement, or inverted
physical scrollbar offsets. Native platform controls beyond layout retain
their backend-specific behavior; test their fine-grained interaction and
typographic behavior on the target device.

## Responsive viewport and safe areas

All six targets expose the same `Context::viewportMetrics()` snapshot in
logical UI units (not physical display pixels). The metrics describe the current
window or browser viewport, not the entire physical screen:

- `size`: full client extent; `safeArea`: left, top, right, bottom insets.
- `contentSize()`: space available to interactive UI, excluding these insets.
- `orientation()`: Unknown, Portrait, Landscape or Square, based on the actual
  viewport dimensions; `aspectRatio()`: full width/height (zero before sizing).
- `viewport()`: the safe content size, for compatibility with native layout.

The host applies safe-area layout automatically. Do not add these insets as
padding a second time. When extra edge padding is intentional, [CSS env()](Styles.md#environment-values-and-safe-area-insets) exposes the physical logical insets. SDL lays out and clips the retained tree in safe-local
coordinates, translates native pointers, and paints the root's surface color
into the unsafe strips. Its popups and menus use the same safe bounds.
UIKit constrains the mounted root to its native safe-area layout guide. AppKit frames a scrolling document inside the window safe area without imposing content constraints on its resizable NSWindow.
Web reserves the browser's CSS `env(safe-area-inset-*)` space in its host
and measures the layout viewport (excluding scrollbars).

Android uses SDL's safe rectangle, including its API 30+ system-bar, display
cutout and gesture insets; the generated host extends SDLActivity to forward
legacy system-bar/cutout insets on API 28/29 and gesture insets on API 29.
Already-inset client areas should not be padded a second time. No changes to
the supported ABIs or minimum API are required. The keyboard is managed by
the platform's normal window resize/keyboard behavior, not a separate IME
inset API.

Imperative code can inspect the initial snapshot and subscribe to changes.
Keep the subscription alive; handle callbacks on the UI thread and defer
tree-ownership changes until dispatch finishes:

```cpp
auto& panel = context.createElement<ui::Panel>();
auto reflow = [&panel](const ui::ViewportMetrics& v) {
  panel.setOrientation(v.contentSize().width >= 600
    ? ui::Orientation::Horizontal : ui::Orientation::Vertical);
};
reflow(context.viewportMetrics());
auto viewportConnection = context.viewportEvents().subscribe<ui::ViewportChanged>(
  [reflow](const auto& event) { reflow(event.value); });
```

SDL contexts are independent per window. The portable backends currently
have a single host per instance. Updates are reactive in a declarative
component's render function, and unchanged snapshots do not notify. Apple
hosts coalesce layout notifications; Web updates after viewport resize.
Insets can change without a size change. Native CSS media queries and a
separate keyboard occlusion API are not implemented by this stage.

## Behavior and constraints

[MenuBar](MenuBar.md) shortcuts work across the tree. Open menus receive pointer hits above the underlying widgets.

Paint and dispatch run pending layout first. Resize in logical units. Use invalidatePaint to request another frame. Call `createElement<T>()` once for the root. A second call throws `std::logic_error` and preserves the tree. Use `setRoot` to replace it explicitly or `setRoot(nullptr)` to clear it. Either operation destroys the old tree and clears input targets. Recursive dispatch, removal and root replacement during input throw std::logic_error.

[API Reference · ui::Context](api:ui::Context)
