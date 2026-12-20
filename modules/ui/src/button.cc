#include <ladybyte/ui/button.h>

namespace ladybyte::ui {
  bool Button::onEvent(const Input& e) {
    if (e.action == Action::Wheel) {
      return false;
    }
    if (e.action == Action::KeyDown || e.action == Action::KeyUp) {
      if (e.key != 13 && e.key != 32) {
        return false;
      }
      if (e.action == Action::Wheel) {
        return false;
      }
      if (e.action == Action::KeyDown && !e.repeat) {
        clicked.publish(Clicked{});
      }
    } else if (e.action == Action::Up && state().hovered) {
      clicked.publish(Clicked{});
    }
    return true;
  }
}  // namespace ladybyte::ui
