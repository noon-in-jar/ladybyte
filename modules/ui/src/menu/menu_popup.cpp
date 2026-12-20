#include <ladybyte/ui/menu/menu_popup.h>

#include <algorithm>
#include <cctype>

namespace ladybyte::ui {
  namespace {
    std::string shortcutLabel(const Shortcut& s) {
      if (!s.display.empty()) {
        return s.display;
      }
      std::string label;
      if (s.modifiers.ctrl) {
        label += "Ctrl+";
      }
      if (s.modifiers.shift) {
        label += "Shift+";
      }
      if (s.modifiers.alt) {
        label += "Alt+";
      }
      if (s.modifiers.meta) {
        label += "Meta+";
      }
      if (s.key >= 33 && s.key <= 126) {
        label += static_cast<char>(std::toupper(s.key));
      } else {
        label += "Key " + std::to_string(s.key);
      }
      return label;
    }
  }  // namespace

  void
  MenuPopup::measure(Menu& menu, text::TextLayoutEngine& engine, const text::FontDescriptor& font) {
    auto& box = menu.popup_;
    box = {0, 0, 120, 0};
    for (auto& ptr : menu.items_) {
      auto& item = *ptr;
      item.row_.height = 9;
      if (item.type_ != MenuItemType::Separator) {
        item.title_ = engine.layout(item.label_, font);
        item.hint_ = engine.layout(item.submenu_ ? "›"
            : item.shortcut_                     ? shortcutLabel(*item.shortcut_)
                                                 : "",
          font);
        item.row_.height = std::max(item.title_.size.height, item.hint_.size.height) + 10;
        box.width = std::max(box.width, item.title_.size.width + item.hint_.size.width + 56);
        if (item.submenu_) {
          measure(*item.submenu_, engine, font);
        }
      }
      box.height += item.row_.height;
    }
  }

  void MenuPopup::arrange(Menu& menu, Size viewport) {
    auto& box = menu.popup_;
    auto anchor = menu.entry_ ? menu.entry_->row_ : menu.tab_;
    box.x = anchor.x;
    box.y = anchor.y + anchor.height;
    if (menu.entry_) {
      box.x = anchor.x + anchor.width;
      if (box.x + box.width > viewport.width) {
        box.x = anchor.x - box.width;
      }
      box.y = anchor.y;
    }
    box.x = std::clamp(box.x, 0.f, std::max(0.f, viewport.width - box.width));
    box.y = std::clamp(box.y, 0.f, std::max(0.f, viewport.height - box.height));
    float y = box.y;
    for (auto& item : menu.items_) {
      item->row_ = {box.x, y, box.width, item->row_.height};
      y += item->row_.height;
      if (item->submenu_) {
        arrange(*item->submenu_, viewport);
      }
    }
  }

  void MenuPopup::paint(const Menu& menu,
    graphics::Canvas& c,
    const Theme& theme,
    const MenuItem* hover) {
    if (menu.items_.empty()) {
      return;
    }
    c.drawRect(menu.popup_, {theme.panel.background});
    for (auto& ptr : menu.items_) {
      auto& item = *ptr;
      auto [x, y, w, h] = item.row_;
      if (item.type_ == MenuItemType::Separator) {
        c.drawRect({x + 6, y + h / 2, w - 12, 1}, {theme.button.border});
        continue;
      }
      if (hover == &item && item.enabled_) {
        c.drawRect(item.row_, {theme.hover});
      }
      auto color = item.enabled_ ? theme.toolbar.foreground : theme.disabled;
      if (item.checked_) {
        c.drawRoundedRect({x + 8, y + h / 2 - 4, 8, 8},
          item.type_ == MenuItemType::Radio ? 4.f : 0.f,
          {color});
      }
      c.drawText(item.title_, {x + 24, y + (h - item.title_.size.height) / 2}, color);
      if (item.shortcut_ || item.submenu_) {
        c.drawText(item.hint_,
          {x + w - 10 - item.hint_.size.width, y + (h - item.hint_.size.height) / 2},
          color);
      }
    }
    c.drawRect(menu.popup_, {theme.button.border, 1, graphics::PaintStyle::Stroke});
  }
}  // namespace ladybyte::ui
