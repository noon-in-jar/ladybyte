#include <ladybyte/ui/form.h>

namespace ladybyte::ui {
  bool Label::activateAssociation() {
    auto* target = detail::associatedElement(*this);
    if (!target) return false;
    const bool focused = target->requestFocus();
    if (auto* button = dynamic_cast<Button*>(target)) button->activateButton();
    else if (auto* toggle = dynamic_cast<Toggle*>(target))
      toggle->onEvent(Input(Action::KeyDown, {}, 32));
    return focused || dynamic_cast<Button*>(target) || dynamic_cast<Toggle*>(target);
  }
  bool Label::onEvent(const Input& e) {
    if (type_ != Type::Label || labelFor().empty()) return false;
    if (e.action == Action::Up && state().hovered) return activateAssociation();
    return e.action == Action::Down;
  }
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
        activateButton();
      }
    } else if (e.action == Action::Up && state().hovered) {
      activateButton();
    }
    return true;
  }
}  // namespace ladybyte::ui
