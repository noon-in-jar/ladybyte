#pragma once
#include <ladybyte/ui/menu/menu_controller.h>

namespace ladybyte::ui {
  /// Owns all menus and entries. Returned references live as long as this bar.
  class LB_UI_API MenuBar final : public Element {
      friend class Context;
      friend class MenuController;
      friend class MenuItem;

    public:
      MenuBar()
        : Element(Type::MenuBar) {
      }

      Menu& addMenu(std::string);
      /// Close popups and destroy all menus outside input dispatch.
      void clearMenus();

      /// Borrow a menu by insertion order.
      Menu& menuAt(std::size_t index) {
        return *menus_.at(index);
      }

      bool interactive() const override {
        return true;
      }

      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      bool shortcut(const Input&);
      bool containsPopup(Vec2) const;
      void paintPopups(graphics::Canvas&) const;
      std::vector<std::unique_ptr<Menu>> menus_;
      MenuController controller_;
  };
}  // namespace ladybyte::ui
