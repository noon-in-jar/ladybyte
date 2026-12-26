#include <ladybyte/ui/menu/menu_bar.h>

#include <stdexcept>

namespace ladybyte::ui {
  Menu::Menu(MenuBar& bar, std::string label, MenuItem* entry)
    : bar_(bar),
      label_(std::move(label)),
      entry_(entry) {
  }

  MenuItem& Menu::addItem(std::string label, MenuItemType type) {
    if (type == MenuItemType::Submenu) {
      throw std::invalid_argument("Use addSubmenu");
    }
    items_.push_back(std::unique_ptr<MenuItem>(new MenuItem(*this, std::move(label), type)));
    items_.back()->index_ = items_.size() - 1;
    text_.invalidate();
    bar_.invalidateLayout();
    return *items_.back();
  }

  Menu& Menu::addSubmenu(std::string label) {
    auto item =
      std::unique_ptr<MenuItem>(new MenuItem(*this, std::move(label), MenuItemType::Submenu));
    item->submenu_.reset(new Menu(bar_, {}, item.get()));
    items_.push_back(std::move(item));
    items_.back()->index_ = items_.size() - 1;
    text_.invalidate();
    bar_.invalidateLayout();
    return *items_.back()->submenu_;
  }

  void Menu::addSeparator() {
    addItem({}, MenuItemType::Separator);
  }
}  // namespace ladybyte::ui
