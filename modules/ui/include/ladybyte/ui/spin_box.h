#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/range.h>
#include <optional>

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
      RangeConstraintState rangeConstraintState() const;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      friend class RangeControl;
      int direction(Vec2) const;
      void cancelEdit();
      std::string draft_;
      std::optional<double> draftValue_;
      int pressed_{};
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
