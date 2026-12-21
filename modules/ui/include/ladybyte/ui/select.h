#pragma once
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
