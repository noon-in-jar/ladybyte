#pragma once
#include <ladybyte/ui.h>

namespace ladybyte::ui {
  class MenuItem;

  struct MenuInvoked final : core::Event {
      explicit MenuInvoked(MenuItem& item)
        : item(item) {
      }

      MenuItem& item;
  };

  struct Shortcut {
      std::uint32_t key;
      Modifiers modifiers{};
      std::string display;
  };
}  // namespace ladybyte::ui
