#pragma once
#include <ladybyte/ui/menu/menu_item.h>
#include <ladybyte/ui/detail/row_text.h>
#include <ladybyte/ui/detail/virtual_rows.h>

namespace ladybyte::ui {
  class MenuBar;

  class LB_UI_API Menu final {
      friend class MenuBar;
      friend class MenuItem;
      friend class MenuController;
      friend class MenuPopup;

    public:
      Menu(const Menu&) = delete;
      Menu& operator=(const Menu&) = delete;
      MenuItem& addItem(std::string, MenuItemType = MenuItemType::Normal);
      Menu& addSubmenu(std::string);
      void addSeparator();

      /// Borrow an item by insertion order, including separators.
      MenuItem& itemAt(std::size_t index) {
        return *items_.at(index);
      }

      /// Borrow the parent entry for a submenu, null for a top-level menu.
      MenuItem* entry() const {
        return entry_;
      }

    private:
      Menu(MenuBar&, std::string, MenuItem* = nullptr);
      MenuBar& bar_;
      std::string label_;
      MenuItem* entry_;
      std::vector<std::unique_ptr<MenuItem>> items_;
      text::TextLayout title_;
      Rect tab_{}, popup_{};
      detail::RowText text_;
      detail::RowViewport viewport_;
      float popupWidth_ = 120;
      struct RowLayouts {
          text::TextLayout title, hint;
      };
      mutable detail::RecycledRows<RowLayouts> rows_;

  };
}  // namespace ladybyte::ui
