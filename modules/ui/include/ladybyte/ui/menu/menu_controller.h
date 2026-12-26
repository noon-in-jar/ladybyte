#pragma once
#include <ladybyte/ui/menu/menu.h>

namespace ladybyte::ui {
  class MenuController {
      friend class MenuBar;
      friend class MenuItem;

    private:
      void close();
      void truncate(std::size_t);
      bool pointer(MenuBar&, const Input&);
      MenuItem* shortcut(Menu&, const Input&) const;
      void invoke(MenuItem&);
      std::vector<Menu*> open_;
      Menu* tab_{};
      MenuItem *hover_{}, *pressed_{};
  };
}  // namespace ladybyte::ui
