#pragma once
#include <ladybyte/ui/label.h>

namespace ladybyte::ui {
  /// Interactive label activated by pointer release, Space or Enter.
  class LB_UI_API Button final : public Label {
    public:
      explicit Button(std::string text)
        : Label(std::move(text)) {
        type_ = Type::Button;
      }

      bool interactive() const override {
        return true;
      }

      bool onEvent(const Input&) override;
      /// Publishes Clicked synchronously. Keep the connection alive.
      core::EventDispatcher clicked;
  };
}  // namespace ladybyte::ui
