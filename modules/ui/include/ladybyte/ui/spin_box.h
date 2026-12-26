#pragma once
#ifdef LB_UI_WEB
  #include <ladybyte/ui/detail/web_widgets.h>
#else
#include <ladybyte/ui/range.h>

namespace ladybyte::ui {
  /// Numeric stepper with decrement and increment buttons.
  class LB_UI_API SpinBox final : public RangeControl {
    public:
      using ChangeEvent = ValueChanged;

      SpinBox()
        : RangeControl(Type::SpinBox) {
      }

      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      int direction(Vec2) const;
      void cancelEdit();
      std::string draft_;
      int pressed_{};
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB
