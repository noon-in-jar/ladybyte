#include <ladybyte/ui/theme.h>

namespace ladybyte::ui {
  Style Theme::resolve(Type type, State state) const {
    bool control = type == Type::Button || type == Type::CheckBox || type == Type::RadioButton
      || type == Type::Switch || type == Type::ComboBox || type == Type::Slider
      || type == Type::SpinBox || type == Type::Select || type == Type::ColorPicker
      || type == Type::DatePicker;
    auto style = type == Type::Panel                     ? panel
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
