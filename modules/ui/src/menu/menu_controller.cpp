#include <ladybyte/ui/menu/menu_bar.h>

namespace ladybyte::ui {
  void MenuController::close() {
    if (!open_.empty()) {
      open_.front()->bar_.floating_.setOpen(false);
    }
    open_.clear();
    tab_ = nullptr;
    hover_ = pressed_ = nullptr;
  }

  void MenuController::invoke(MenuItem& item) {
    close();
    item.parent_.bar_.invalidatePaint();
    if (item.type_ == MenuItemType::Checkable) {
      item.setChecked(!item.checked_);
    }
    if (item.type_ == MenuItemType::Radio) {
      item.setChecked(true);
    }
    item.invoked.publish(MenuInvoked{item});
  }

  MenuItem* MenuController::shortcut(Menu& menu, const Input& input) const {
    for (auto& item : menu.items_) {
      if (!item->enabled_) {
        continue;
      }
      if (item->submenu_) {
        if (auto* match = shortcut(*item->submenu_, input)) {
          return match;
        }
      }
      auto& s = item->shortcut_;
      if (s && s->key == input.key && s->modifiers == input.modifiers) {
        return item.get();
      }
    }
    return nullptr;
  }

  bool MenuController::pointer(MenuBar& bar, const Input& e) {
    tab_ = nullptr;
    hover_ = nullptr;
    // Deepest popup wins when a submenu flips over its parent.
    for (auto i = open_.size(); i > 0; --i) {
      auto& menu = *open_[i - 1];
      if (!menu.popup_.contains(e.position)) {
        continue;
      }
      for (auto& item : menu.items_) {
        if (!item->row_.contains(e.position)) {
          continue;
        }
        open_.resize(i);
        if (item->enabled_) {
          hover_ = item.get();
          if (item->submenu_) {
            open_.push_back(item->submenu_.get());
          }
        }
        break;
      }
      break;
    }
    if (!bar.containsPopup(e.position) && bar.bounds().contains(e.position)) {
      for (auto& menu : bar.menus_) {
        if (!menu->tab_.contains(e.position)) {
          continue;
        }
        tab_ = menu.get();
        if (e.action == Action::Down && !open_.empty() && open_.front() == tab_) {
          open_.clear();
        } else if (e.action == Action::Down || !open_.empty()) {
          open_ = {tab_};
        }
        break;
      }
    }
    bar.floating_.setOpen(!open_.empty());
    bar.invalidatePaint();
    if (e.action == Action::Down) {
      pressed_ = hover_;
      if (!tab_ && !bar.containsPopup(e.position)) {
        close();
      }
    } else if (e.action == Action::Up) {
      auto* pressed = std::exchange(pressed_, nullptr);
      if (hover_ && hover_ == pressed && !hover_->submenu_) {
        invoke(*hover_);
      } else if (!bar.bounds().contains(e.position) && !bar.containsPopup(e.position)) {
        close();
      }
    }
    return true;
  }
}  // namespace ladybyte::ui
