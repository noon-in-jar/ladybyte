#include <ladybyte/ui/menu/menu_bar.h>

#include <stdexcept>

namespace ladybyte::ui {
  MenuItem::MenuItem(Menu& parent, std::string label, MenuItemType type)
    : parent_(parent),
      label_(std::move(label)),
      type_(type),
      enabled_(type != MenuItemType::Separator) {
  }

  MenuItem::~MenuItem() = default;

  void MenuItem::setEnabled(bool enabled) {
    if (type_ == MenuItemType::Separator || enabled_ == enabled) {
      return;
    }
    enabled_ = enabled;
    if (!enabled) {
      parent_.bar_.controller_.close();
    }
    parent_.bar_.invalidatePaint();
  }

  void MenuItem::setChecked(bool checked) {
    if (type_ != MenuItemType::Radio && type_ != MenuItemType::Checkable) {
      throw std::logic_error("Item has no checked state");
    }
    if (checked && type_ == MenuItemType::Radio) {
      for (auto& peer : parent_.items_) {
        if (peer->type_ == MenuItemType::Radio) {
          peer->checked_ = false;
        }
      }
    }
    checked_ = checked;
    parent_.bar_.invalidatePaint();
  }

  void MenuItem::setShortcut(std::optional<Shortcut> shortcut) {
    if (shortcut && (!shortcut->key || submenu_ || type_ == MenuItemType::Separator)) {
      throw std::invalid_argument("Expected an actionable item and nonzero key");
    }
    shortcut_ = std::move(shortcut);
    parent_.text_.invalidate();
    parent_.bar_.invalidateLayout();
  }
}  // namespace ladybyte::ui
