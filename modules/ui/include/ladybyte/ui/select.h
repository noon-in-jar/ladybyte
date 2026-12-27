#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/combo_box.h>

namespace ladybyte::ui {
  /// Single-choice dropdown with ComboBox behavior and a separate CSS selector.
  class LB_UI_API Select final : public ComboBox {
    public:
      explicit Select(std::vector<std::string> items = {})
        : ComboBox(Type::Select, std::move(items)) {
      }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
