#pragma once
#ifdef LB_UI_WEB
  #include <ladybyte/ui/detail/web_widgets.h>
#else
#include <ladybyte/ui/label.h>

namespace ladybyte::ui {
  /// Interactive label activated by pointer release, Space or Enter.
  class LB_UI_API Button final : public Label, public detail::ButtonEvents {
    public:
      explicit Button(std::string text)
        : Label(std::move(text)) {
        type_ = Type::Button;
      }

      bool interactive() const override {
        return true;
      }

      bool onEvent(const Input&) override;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB
