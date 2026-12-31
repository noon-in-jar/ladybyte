#include <ladybyte/ui/context.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <ladybyte/ui/menu/menu_popup.h>

#include <algorithm>
#include "../forced_palette_access.h"

namespace ladybyte::ui {
  void MenuBar::clearMenus() {
    checkMutation();
    controller_.close();
    menus_.clear();
    invalidateLayout();
  }

  Menu& MenuBar::addMenu(std::string title) {
    menus_.push_back(std::unique_ptr<Menu>(new Menu(*this, std::move(title))));
    invalidateLayout();
    return *menus_.back();
  }

  Size MenuBar::measureContent(Size, text::TextLayoutEngine& engine) {
    auto size = Element::measureContent({unbounded, unbounded}, engine);
    auto font = style().font;
    engine_ = engine;
    for (auto& menu : menus_) {
      menu->title_ = engine.layout(menu->label_, font);
      menu->tab_.width = menu->title_.size.width + 20;
      size.width += menu->tab_.width;
      size.height = std::max(size.height, menu->title_.size.height);
    }
    for (auto* menu : controller_.open_) MenuPopup::measure(*menu, engine, font);
    return size;
  }

  void MenuBar::arrange(Rect r) {
    // A root element receives the full viewport even when its content is shorter.
    auto padding = style().padding;
    float height = layout_.size.height;
    for (auto& menu : menus_) {
      height = std::max(height, menu->title_.size.height);
    }
    r.height = std::min(r.height, height + padding.top + padding.bottom);
    Element::arrange(r);
    viewport_ = context_ ? context_->viewport() : Size{r.width, r.height};
    float x = content().x + layout_.size.width - scrollOffset().x;
    for (auto& menu : menus_) {
      menu->tab_ = {x, r.y, menu->tab_.width, r.height};
      x += menu->tab_.width;
    }
    for (auto* menu : controller_.open_) MenuPopup::arrange(*menu, viewport_);
  }

  void MenuBar::preparePopup(Menu& menu) {
    if (!engine_) return;
    MenuPopup::measure(menu, *engine_, style().font);
    MenuPopup::arrange(menu, viewport_);
  }

  void MenuBar::paint(graphics::Canvas& c) const {
    Element::paint(c);
    c.save();
    c.clipRect(bounds_);
    auto theme = context_ ? context_->theme() : Theme{};
    const auto resolved=style();
    const auto* forced=detail::ForcedPaletteAccess::automatic(context_,resolved);
    using C=detail::SystemColor;
    for (auto& menu : menus_) {
      auto r = menu->tab_;
      const bool open=!controller_.open_.empty()&&controller_.open_.front()==menu.get();
      const bool hovered=controller_.tab_==menu.get();
      if(open||hovered) c.drawRect(r,{forced?*forced->get(C::Highlight):open?theme.pressed:theme.hover});
      c.drawText(menu->title_,
        {r.x + 10, r.y + (r.height - menu->title_.size.height) / 2},
        forced&&(open||hovered)?*forced->get(C::HighlightText):resolved.foreground);
    }
    c.restore();
  }

  void MenuBar::paintPopups(graphics::Canvas& c) const {
    for (auto* menu : controller_.open_) {
      MenuPopup::paint(*menu, c, context_->theme(), controller_.hover_,
        detail::ForcedPaletteAccess::automatic(context_,style()));
    }
  }

  bool MenuBar::containsPopup(Vec2 p) const {
    return std::ranges::any_of(controller_.open_, [p](auto* m) {
      return m->popup_.contains(p);
    });
  }

  bool MenuBar::shortcut(const Input& e) {
    for (auto& menu : menus_) {
      if (auto* item = controller_.shortcut(*menu, e)) {
        if (!e.repeat) {
          controller_.invoke(*item);
        }
        return true;
      }
    }
    return false;
  }

  bool MenuBar::onEvent(const Input& e) {
    switch (e.action) {
      case Action::Down:
      case Action::Up:
      case Action::Move:
      case Action::Wheel:
        return controller_.pointer(*this, e);
      case Action::Leave:
        controller_.hover_ = nullptr;
        controller_.tab_ = nullptr;
        invalidatePaint();
        return false;
      case Action::KeyDown:
        if (e.key != 27 || controller_.open_.empty()) {
          return false;
        }
        [[fallthrough]];
      case Action::Cancel:
      case Action::Blur:
        controller_.close();
        invalidatePaint();
        return true;
      default:
        return false;
    }
  }
}  // namespace ladybyte::ui
