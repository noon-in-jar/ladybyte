#pragma once
#include <ladybyte/ui/panel.h>

namespace ladybyte::ui {
  /// Horizontal panel with toolbar styling and six logical units of spacing.
  class Toolbar final : public Panel {
    public:
      Toolbar()
        : Panel(Orientation::Horizontal, 6) {
        type_ = Type::Toolbar;
      }
  };
}  // namespace ladybyte::ui
