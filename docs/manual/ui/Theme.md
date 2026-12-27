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

## Material tokens and initial coverage

The public `<ladybyte/ui/theme.h>` header defines the Theme interface and
MaterialTheme subclass; `theme_tokens.h` contains the shared semantic
color, shape, spacing, elevation and interaction-state tokens. These
are Ladybyte's Material-inspired baseline, not an external UI library or
dynamic-color algorithm.

The initial preset establishes the palette and basic surfaces, buttons,
text fields (SDL and Web), label text and common accent colors. SDL popup
surfaces use the Material surface palette rather than a filled button color. Web uses
a root-scoped low-priority CSS layer and actual browser widgets; Apple
projects default colors/surfaces through its existing style resolver
without replacing text editing or other native control semantics. UIKit
and AppKit keep system typography/scaling and native glyphs, popup rows,
and any unsupported rendering features (including glyphs or native materials
that follow OS color appearance independently of an explicit Material scheme). The SDL custom widgets retain
existing geometry/painting; the MenuBar retains its independent CSS behavior and existing popup geometry.
Dedicated component variants, precise Material metrics and glyphs, elevation
rendering, complete state styling and additional Material components are
not implemented in this foundation. No claim of pixel or widget parity is made.

Author CSS and explicit widget styles remain higher precedence than
theme defaults. The Web theme scope uses reserved `--lb-theme-*`
visual tokens owned by its host and removes them when reset. On Apple,
resetting the theme restores native default colors and appearance;
authored declarations still apply. See [UI styles](Styles.md) for platform
CSS differences and examples.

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
