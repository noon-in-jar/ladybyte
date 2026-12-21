#pragma once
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
