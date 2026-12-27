#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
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
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
