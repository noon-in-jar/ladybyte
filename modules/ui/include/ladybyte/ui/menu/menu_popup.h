#pragma once
#include <ladybyte/ui/menu/menu.h>

namespace ladybyte::ui {
  namespace detail { struct ForcedPalette; }
  class MenuPopup {
      friend class MenuBar;
      friend class MenuController;
      static void measure(Menu&, text::TextLayoutEngine&, const text::FontDescriptor&);
      static void arrange(Menu&, Size viewport);
      static Rect row(const Menu&, std::size_t);
      static void scroll(Menu&, double);
      static MenuItem* hit(Menu&, Vec2);
      static void paint(const Menu&, graphics::Canvas&, const Theme&, const MenuItem* hover, const detail::ForcedPalette* forced);
  };
}  // namespace ladybyte::ui
