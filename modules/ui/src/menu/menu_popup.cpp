#include <ladybyte/ui/menu/menu_popup.h>

#include <algorithm>
#include <cctype>
#include <ladybyte/ui/detail/forced_colors.h>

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
    if (!menu.text_.matches(engine, font)) {
      float width = 120;
      std::vector<double> heights;
      heights.reserve(menu.items_.size());
      for (const auto& ptr : menu.items_) {
        auto& item = *ptr;
        if (item.type_ == MenuItemType::Separator) {
          heights.push_back(9);
          continue;
        }
        auto title = engine.layout(item.label_, font);
        auto hint = engine.layout(item.submenu_ ? "›"
          : item.shortcut_ ? shortcutLabel(*item.shortcut_) : "", font);
        heights.push_back(std::max(title.size.height, hint.size.height) + 10);
        width = std::max(width, title.size.width + hint.size.width + 56);
      }
      menu.viewport_.variable(heights);
      menu.popupWidth_ = width;
      menu.text_.reset(engine, font);
      menu.rows_.clear();
    }
    // Closed descendants are measured only when they become visible.
  }

  Rect MenuPopup::row(const Menu& menu, std::size_t index) {
    return {menu.popup_.x,
      menu.popup_.y + float(menu.viewport_.start(index) - menu.viewport_.offset()),
      menu.popup_.width, float(menu.viewport_.height(index))};
  }

  void MenuPopup::arrange(Menu& menu, Size viewport) {
    auto& box = menu.popup_;
    auto anchor = menu.entry_ ? row(menu.entry_->parent_, menu.entry_->index_) : menu.tab_;
    box.width = std::min(menu.popupWidth_, std::max(0.f, viewport.width));
    box.height = float(std::min(menu.viewport_.total(), double(std::max(0.f, viewport.height))));
    box.x = anchor.x;
    box.y = anchor.y + anchor.height;
    if (menu.entry_) {
      box.x = anchor.x + anchor.width;
      if (box.x + box.width > viewport.width) box.x = anchor.x - box.width;
      box.y = anchor.y;
    } else {
      auto below = std::max(0.f, viewport.height - anchor.y - anchor.height);
      auto above = std::max(0.f, anchor.y);
      box.height = std::min(box.height, std::max(above, below));
      if (box.height > below) box.y = anchor.y - box.height;
    }
    box.x = std::clamp(box.x, 0.f, std::max(0.f, viewport.width - box.width));
    box.y = std::clamp(box.y, 0.f, std::max(0.f, viewport.height - box.height));
    menu.viewport_.viewport(box.height);
  }

  MenuItem* MenuPopup::hit(Menu& menu, Vec2 point) {
    if (!menu.popup_.contains(point)) return nullptr;
    auto index = menu.viewport_.at(menu.viewport_.offset() + point.y - menu.popup_.y);
    return index < menu.items_.size() ? menu.items_[index].get() : nullptr;
  }

  void MenuPopup::scroll(Menu& menu, double delta) {
    menu.viewport_.scrollTo(menu.viewport_.offset() + delta);
  }

  void MenuPopup::paint(const Menu& menu,
    graphics::Canvas& c,
    const Theme& theme,
    const MenuItem* hover, const detail::ForcedPalette* forced) {
    using C=detail::SystemColor;
    if (menu.items_.empty() || !menu.text_) return;
    c.save();
    c.clipRect(menu.popup_);
    c.drawRect(menu.popup_, {forced?*forced->get(C::Canvas):theme.palette ? theme.palette->surfaceContainer : theme.panel.background});
    auto range = menu.viewport_.visible();
    menu.rows_.retain(range);
    for (auto index = range.first; index < range.end; ++index) {
      auto& item = *menu.items_[index];
      auto bounds = row(menu, index);
      auto [x, y, w, h] = bounds;
      if (item.type_ == MenuItemType::Separator) {
        c.drawRect({x + 6, y + h / 2, w - 12, 1}, {forced?*forced->get(C::ButtonBorder):theme.palette ? theme.palette->outlineVariant : theme.button.border});
        continue;
      }
      const auto& layout = menu.rows_.get(index, [&](auto) {
        return Menu::RowLayouts{menu.text_.shape(item.label_),
          menu.text_.shape(item.submenu_ ? "›" : item.shortcut_ ? shortcutLabel(*item.shortcut_) : "")};
      });
      const bool highlighted=hover==&item&&item.enabled_;
      if(highlighted)c.drawRect(bounds,{forced?*forced->get(C::Highlight):theme.hover});
      auto color=forced?*forced->get(!item.enabled_?C::GrayText:highlighted?C::HighlightText:C::CanvasText):
        item.enabled_?theme.toolbar.foreground:theme.disabled;
      if (item.checked_) {
        c.drawRoundedRect({x + 8, y + h / 2 - 4, 8, 8},
          item.type_ == MenuItemType::Radio ? 4.f : 0.f, {!forced&&theme.palette&&item.enabled_?theme.palette->primary:color});
      }
      c.drawText(layout.title, {x + 24, y + (h - layout.title.size.height) / 2}, color);
      if (item.shortcut_ || item.submenu_) {
        c.drawText(layout.hint,
          {x + w - 10 - layout.hint.size.width, y + (h - layout.hint.size.height) / 2}, color);
      }
    }
    c.drawRect(menu.popup_, {forced?*forced->get(C::ButtonBorder):theme.palette ? theme.palette->outline : theme.button.border, 1, graphics::PaintStyle::Stroke});
    c.restore();
  }
}  // namespace ladybyte::ui
