#pragma once
#ifdef LB_UI_WEB
  #include <ladybyte/ui/detail/web_widgets.h>
#else
#include <ladybyte/ui/panel.h>

namespace ladybyte::ui {
  /// Horizontal panel with toolbar styling and six logical units of spacing.
  class Toolbar final : public Panel {
    public:
      Toolbar()
        : Panel(Orientation::Horizontal, toolbarSpacing) {
        type_ = Type::Toolbar;
      }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB
