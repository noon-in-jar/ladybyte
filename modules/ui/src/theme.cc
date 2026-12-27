#include <ladybyte/ui/theme.h>

namespace ladybyte::ui {
  Theme Theme::fromTokens(ThemeTokens tokens) {
    validateThemeTokens(tokens);
    Theme result;
    result.palette = tokens;
    result.panel = result.resolve(Type::Panel, {});
    result.toolbar = result.resolve(Type::Toolbar, {});
    result.label = result.resolve(Type::Label, {});
    result.button = result.resolve(Type::Button, {});
    result.hover = themeMix(tokens.surfaceContainer, tokens.onSurface, tokens.hoverOpacity);
    result.pressed = themeMix(tokens.surfaceContainer, tokens.onSurface, tokens.pressedOpacity);
    result.focus = tokens.primary;
    result.disabled = themeMix(tokens.surface, tokens.onSurface, tokens.disabledContentOpacity);
    return result;
  }

  Style Theme::resolve(Type type, State state) const {
    if (palette) {
      const auto a = widgetTheme(*palette, type, state);
      Style s;
      s.background = a.background;
      s.foreground = a.foreground;
      s.border = a.border;
      s.placeholder = a.placeholder;
      s.radius = a.radius;
      s.borderWidth = a.borderWidth;
      s.padding = a.padding;
      s.font.size = a.fontSize;
      if (isHeading(type)) s.font.bold = true;
      if (type == Type::Pre) s.font.family = "monospace";
      s.minimumHeight = a.minimumHeight;
      s.widgetTheme = a;
      if (a.focusRing) {
        s.frame.outline.width = 2;
        s.frame.outline.style = BorderStyle::Solid;
        s.frame.outline.color = palette->primary;
        s.frame.offset = 2;
      }
      return s;
    }
    bool control = type == Type::Button || type == Type::Summary || type == Type::CheckBox || type == Type::RadioButton
      || type == Type::Switch || type == Type::ComboBox || type == Type::Slider
      || type == Type::FileInput || type == Type::SpinBox || type == Type::Select || type == Type::ColorPicker
      || type == Type::DatePicker;
    auto style = (type == Type::Panel || isOverlayType(type)) ? panel
      : (type == Type::Toolbar || type == Type::MenuBar) ? toolbar
      : control                                          ? button
                                                         : label;
    if (type == Type::TextInput || type == Type::TextArea) {
      style = button;
    }
    if (type == Type::Window) style = panel;
    if (isHeading(type)) {
      style.font.size *= headingScale(type);
      style.font.bold = true;
    }
    if (type == Type::Pre) style.font.family = "monospace";
    if (type == Type::Blockquote) style.padding = {16, 0, 0, 0};
    if (state.disabled) {
      style.foreground = disabled;
    } else if (control) {
      if (state.pressed) {
        style.background = pressed;
      } else if (state.hovered) {
        style.background = hover;
      }
    }
    if (state.focusVisible) {
      style.borderWidth = 2;
      style.border = focus;
    }
    return style;
  }
}  // namespace ladybyte::ui
