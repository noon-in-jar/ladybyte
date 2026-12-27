#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/check_box.h>

namespace ladybyte::ui {
  /// Binary choice painted as a sliding thumb.
  class Switch final : public Toggle {
    public:
      explicit Switch(std::string text = {}, bool checked = false)
        : Toggle(Type::Switch, std::move(text), checked) {
      }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
