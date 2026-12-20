#pragma once
#include <ladybyte/ui/menu/menu_events.h>
#include <ladybyte/ui/menu/menu_item_type.h>

namespace ladybyte::ui {
  class Menu;

  class LB_UI_API MenuItem final {
      friend class Menu;
      friend class MenuPopup;
      friend class MenuController;

    public:
      ~MenuItem();
      MenuItem(const MenuItem&) = delete;
      MenuItem& operator=(const MenuItem&) = delete;

      MenuItemType type() const {
        return type_;
      }

      const std::string& label() const {
        return label_;
      }

      bool checked() const {
        return checked_;
      }

      bool enabled() const {
        return enabled_;
      }

      void setEnabled(bool);
      void setChecked(bool);
      void setShortcut(std::optional<Shortcut>);
      /// Publishes MenuInvoked after updating selection.
      core::EventDispatcher invoked;

    private:
      MenuItem(Menu&, std::string, MenuItemType);
      Menu& parent_;
      std::string label_;
      MenuItemType type_;
      bool checked_{}, enabled_ = true;
      std::optional<Shortcut> shortcut_;
      std::unique_ptr<Menu> submenu_;
      text::TextLayout title_, hint_;
      Rect row_;
  };
}  // namespace ladybyte::ui
