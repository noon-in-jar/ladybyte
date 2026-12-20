#pragma once
#include <ladybyte/ui/menu/menu.h>

namespace ladybyte::ui {
  class MenuPopup {
      friend class MenuBar;
      static void measure(Menu&, text::TextLayoutEngine&, const text::FontDescriptor&);
      static void arrange(Menu&, Size viewport);
      static void paint(const Menu&, graphics::Canvas&, const Theme&, const MenuItem* hover);
  };
}  // namespace ladybyte::ui
