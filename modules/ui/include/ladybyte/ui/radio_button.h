#pragma once
#include <ladybyte/ui/check_box.h>

namespace ladybyte::ui {
  /// At most one checked radio per group among direct siblings.
  class LB_UI_API RadioButton final : public Toggle {
    public:
      explicit RadioButton(std::string text = {}, bool checked = false)
        : Toggle(Type::RadioButton, std::move(text), checked) {
      }

      void setGroup(std::string);

      const std::string& group() const {
        return group_;
      }

    private:
      void attach(Context*) override;
      void excludePeers() override;
      std::string group_;
  };
}  // namespace ladybyte::ui
