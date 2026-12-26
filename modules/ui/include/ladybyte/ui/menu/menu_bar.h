#pragma once
#include <ladybyte/ui/menu/menu_controller.h>
#include <ladybyte/ui/popup.h>

namespace ladybyte::ui {
  /// Owns all menus and entries. Returned references live as long as this bar.
  class LB_UI_API MenuBar final : public Element {
      detail::ControlPopup floating_;

      Portal* controlPopup() override {
        return &floating_;
      }
      friend class MenuController;
      friend class MenuItem;

    public:
      MenuBar()
        : Element(Type::MenuBar) {
        floating_.contains = [this](Vec2 p) {
          return containsPopup(p);
        };
        floating_.draw = [this](graphics::Canvas& c) {
          paintPopups(c);
        };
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
      bool shortcut(const Input&) override;
      bool containsPopup(Vec2) const;
      void paintPopups(graphics::Canvas&) const;
      void preparePopup(Menu&);
      std::optional<text::TextLayoutEngine> engine_;
      Size viewport_{};
      std::vector<std::unique_ptr<Menu>> menus_;
      MenuController controller_;
  };
}  // namespace ladybyte::ui
