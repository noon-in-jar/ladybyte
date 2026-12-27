#include <ladybyte/ui/theme.h>

namespace ladybyte::ui {
  namespace {
    Color mix(Color base, Color layer, float opacity) {
      auto channel = [opacity](auto a, auto b) {
        return static_cast<std::uint8_t>(a + (float(b) - a) * opacity + .5f);
      };
      return {channel(base.red, layer.red), channel(base.green, layer.green),
        channel(base.blue, layer.blue)};
    }
  }

  Theme Theme::fromTokens(ThemeTokens tokens) {
    validateThemeTokens(tokens);
    Theme result;
    result.palette = tokens;
    result.panel.background = tokens.surface;
    result.panel.foreground = tokens.onSurface;
    result.toolbar.background = tokens.surfaceContainer;
    result.toolbar.foreground = tokens.onSurface;
    result.label.foreground = tokens.onSurface;
    result.label.font.size = tokens.bodySize;
    result.button = result.label;
    result.button.background = tokens.primary;
    result.button.foreground = tokens.onPrimary;
    result.button.border = tokens.primary;
    result.button.borderWidth = 0;
    result.button.radius = tokens.radiusLarge;
    result.button.padding = {16, 10, 16, 10};
    result.button.font.size = tokens.labelSize;
    result.hover = mix(tokens.surface, tokens.onSurface, tokens.hoverOpacity);
    result.pressed = mix(tokens.surface, tokens.onSurface, tokens.pressedOpacity);
    result.focus = tokens.primary;
    result.disabled = mix(tokens.surface, tokens.onSurface, tokens.disabledContentOpacity);
    return result;
  }

  Style Theme::resolve(Type type, State state) const {
    bool control = type == Type::Button || type == Type::CheckBox || type == Type::RadioButton
      || type == Type::Switch || type == Type::ComboBox || type == Type::Slider
      || type == Type::SpinBox || type == Type::Select || type == Type::ColorPicker
      || type == Type::DatePicker;
    auto style = type == Type::Panel                     ? panel
      : (type == Type::Toolbar || type == Type::MenuBar) ? toolbar
      : control                                          ? button
                                                         : label;
    // Only the foundation styles are Material-specific in this pass.
    // Non-button widgets retain their existing painting and geometry.
    if (palette && type != Type::Button) {
      const auto& tokens = *palette;
      if (control || type == Type::TextInput || type == Type::TextArea) {
        style = label;
        style.background = tokens.surface;
        style.border = tokens.outline;
        style.radius = tokens.radiusSmall;
        style.padding = {8, 6, 8, 6};
        style.borderWidth = 1;
        style.placeholder = tokens.onSurfaceVariant;
        if (type == Type::Slider || type == Type::Switch) style.foreground = tokens.primary;
      } else if (type == Type::ProgressBar) {
        style.foreground = tokens.primary;
        style.border = tokens.outlineVariant;
      }
      if (state.disabled) style.foreground = disabled;
      else if (control && (state.pressed || state.hovered))
        style.background = mix(tokens.surface, tokens.onSurface,
          state.pressed ? tokens.pressedOpacity : tokens.hoverOpacity);
      if (state.focusVisible) {
        style.border = focus;
        style.borderWidth = 2;
      }
      return style;
    }
    if (palette && type == Type::Button && state.disabled)
      style.background = mix(palette->surface, palette->onSurface, palette->disabledContainerOpacity);
    if (type == Type::TextInput || type == Type::TextArea) {
      style = button;
    }
    if (state.disabled) {
      style.foreground = disabled;
    } else if (control) {
      if (state.pressed) {
        style.background = palette ? mix(style.background, style.foreground, palette->pressedOpacity) : pressed;
      } else if (state.hovered) {
        style.background = palette ? mix(style.background, style.foreground, palette->hoverOpacity) : hover;
      }
    }
    if (state.focusVisible) {
      style.borderWidth = 2;
      style.border = focus;
    }
    return style;
  }
}  // namespace ladybyte::ui
