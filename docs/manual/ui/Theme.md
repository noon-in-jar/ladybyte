# Theme

The default appearance is the existing Ladybyte/host appearance. Opt into a
Material Design 3-inspired theme with the same selection API on the SDL, Web,
UIKit and AppKit renderers; no extra UI library or asset is needed.

## Choose a theme object

```cpp
#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative.h>

using namespace ladybyte;
ui::Context tree;
tree.setTheme(ui::MaterialTheme("dark"));
auto& root = tree.createElement<ui::Panel>();
auto& save = root.createElement<ui::Button>("Save");

tree.setTheme(ui::MaterialTheme("light"));
tree.resetTheme(); // Restore native/default appearance.
```

The Context owns the supplied theme object (or a shared pointer to a
`Theme` subclass). `activeTheme()` exposes its name and variant.
A detached Context does not change an active host. Reapplying a theme
preserves the mounted controls, their values, events, author CSS and
LBX component identity. It can change measurements and layout.

Material defines the variants `"light"`, `"dark"` and `"system"` itself.
System samples the browser or Apple host's current appearance upon
application; SDL uses a light fallback. The host does not prescribe a list
of valid theme names or variants. The same API can support another
third-party theme without changing the engine:

```cpp
struct StudioTheme : ui::Theme {
  std::string_view name() const override { return "Studio"; }
  std::string_view variant() const override { return "mocha"; }
  std::optional<ui::ThemeTokens> tokens(bool systemDark) const override {
    auto t = ui::materialTokens("dark", systemDark);
    t.primary = {203, 166, 247};
    return t;
  }
};

tree.setTheme(StudioTheme{});
```

A subclass may choose any variant names, compute its own semantic token
values, and respect or ignore the host dark appearance hint. The host
receives only resolved tokens; there is no centralized theme enum. An
explicit Context is required for changing themes at runtime. The portable
implicit-root overload also accepts a shared theme object at mount time:

```cpp
ui::declarative::setContent(application(),
  std::make_shared<ui::MaterialTheme>("light"));
```

## Material tokens and widget styling

The public `<ladybyte/ui/theme.h>` header defines the Theme interface and
MaterialTheme subclass; `theme_tokens.h` contains shared semantic color,
shape, spacing, elevation and interaction-state tokens. These are
Ladybyte's Material-inspired defaults, not an external UI library or a
dynamic-color algorithm. A custom token-producing Theme subclass uses
the same control treatment. Legacy SDL themes without tokens and the
default native/system appearance are unchanged.

The renderer-neutral `widgetTheme(tokens, type, state)` resolver assigns
each existing widget its content, surface, outline and (where appropriate)
indicator roles. Text color and checked indicator color are independent.
A selected checkbox, for example, has a primary fill with an on-primary
checkmark but retains on-surface label text. Disabled colors use the
semantic surface and content opacity tokens, and interactive widgets use
hover/press state layers and a visible keyboard focus indicator. Filled
buttons, outlined editors and choices, compact separators/tracks and
control minimum heights derive from shared roles.

| Widget family | Default token treatment |
| --- | --- |
| Panel, Toolbar, semantic containers, Element | Surface and surface-container roles; non-root semantic containers stay transparent |
| Label, Image, Canvas | Body foreground; image and canvas content are not recolored |
| Button | Primary fill, on-primary label, large shape, hover/pressed/disabled layers and focus ring |
| CheckBox, RadioButton, Switch | Independent checked and unchecked indicator roles, mixed checkbox uses the selected indicator with a dash, on-surface label, disabled state, interaction layer |
| TextInput, TextArea | Surface, outline, placeholder, selection and focus treatment |
| ComboBox, Select, SpinBox, ColorPicker, DatePicker | Outlined control, surface and content colors; SDL selection and picker popups use surface-container |
| Slider, ProgressBar, Separator, ScrollBar | Primary fill/indicator, outline-variant track and separator, outline scrollbar thumb |
| MenuBar (SDL) | Surface-container bar/popup, row interaction colors and enabled/disabled text |

The same token roles apply to a widget's imperative and LBX forms. SDL
draws the glyphs, tracks and state layers itself. On Web, the reserved
`--lb-theme-*` tokens style genuine browser controls in a root-scoped
low-priority CSS layer. Range inputs and select popups retain their native
browser behavior and platform-dependent geometry. Zero progress remains
determinate. Author CSS overrides the theme; native minimum heights can
be overridden by an explicit height, and Web minimum heights can be
overridden with `min-height`.

UIKit and AppKit project the shared color, padding, shape, font and
minimum-size roles through their native style-tree adapter. UIKit uses
native symbol, switch, slider and progress tints; AppKit uses native
checkbox/radio tint and slider fill. AppKit's system switch and progress
indicator keep their OS-controlled presentation. Native menus, editor
internals, popup rows, focus/highlight rendering and animations remain
platform controls rather than pixel-identical Material replacements.
Token typography is an opt-in font size; authored typography continues
to take precedence. Apple runtime and appearance need validation with
the actual SDK/device. Controls not implemented by a backend are not
made available simply by selecting this theme.

The theme does not implement specialized Material variants (filled vs.
outlined vs. tonal buttons), ripple animation, custom elevation/shadows,
the complete Material glyph set, or additional Material components such
as chips, badges, cards and snackbars yet.

Author CSS and explicit widget styles remain higher precedence than
theme defaults. The Web theme scope uses reserved host-owned visual
tokens, and removes them when reset. On every backend, resetting a theme
restores the native defaults; authored styles, state, and focus remain.
See [UI styles](Styles.md) for supported properties and examples.

References: [Material 3 design tokens](https://m3.material.io/foundations/design-tokens/overview),
[color roles](https://m3.material.io/styles/color/the-color-system/),
[typography](https://m3.material.io/styles/typography/overview),
[elevation](https://m3.material.io/styles/elevation/applying-elevation),
and [components](https://m3.material.io/components/).

## Existing custom SDL Theme API

The SDL renderer still supports a custom `Theme` as previously documented.
It selects a base Style by element Type and resolves state colors. Apply to
a whole [Context](Context.md). For example:

```cpp
ui::Context tree;
ui::Theme theme;
theme.panel.background = {245, 248, 255};
theme.toolbar.padding = {8, 4, 8, 4};
theme.label.font.size = 16;
theme.button.radius = 8;
theme.hover = {210, 230, 250};
auto preview = theme.resolve(ui::Type::Button, {.hovered = true});
tree.setTheme(theme);
```

Legacy SDL Theme value objects retain their previous defaults and resolution
behavior. `theme()` exposes resolved SDL style values; `activeTheme()`
identifies an optional, retained polymorphic theme.
`resetTheme()` restores the original default Theme.

Style holds foreground, background, border color and width, radius,
padding and font. In the legacy default Theme, disabled changes foreground.
Active buttons prefer pressed over hover and use the focus border when
[focus is visible](FocusManager.md). Checked has no special treatment.

[API Reference · ui::Theme](api:ui::Theme)
