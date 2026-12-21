# Theme

Selects a base Style by element Type and resolves state colors. Apply to a whole [Context](Context.md).

## Example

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

## Behavior and constraints

Style holds foreground, background, border color and width, radius, padding and font. Disabled changes foreground. Active buttons prefer pressed over hover and use the focus border when [focus is visible](FocusManager.md). Checked has no special treatment. See [UI styles](Styles.md) for CSS precedence and overrides.

[API Reference · ui::Theme](api:ui::Theme)
