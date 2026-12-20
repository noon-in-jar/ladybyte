#include <ladybyte/ui/theme.h>

namespace ladybyte::ui {
  Style Theme::resolve(Type type, State state) const {
    auto style = type == Type::Panel                     ? panel
      : (type == Type::Toolbar || type == Type::MenuBar) ? toolbar
      : type == Type::Button                             ? button
                                                         : label;
    if (state.disabled) {
      style.foreground = disabled;
    } else if (type == Type::Button) {
      if (state.pressed) {
        style.background = pressed;
      } else if (state.hovered) {
        style.background = hover;
      }
      if (state.focused) {
        style.border = focus;
      }
    }
    return style;
  }
}  // namespace ladybyte::ui
