#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/range.h>

namespace ladybyte::ui {
  /// Horizontal slider with continuous pointer tracking and stepped keys.
  class LB_UI_API Slider final : public RangeControl {
    public:
      using ChangeEvent = ValueChanged;

      Slider()
        : RangeControl(Type::Slider) {
      }

      void paint(graphics::Canvas& c) const override {
        paintTrack(c, true);
      }

      bool onEvent(const Input&) override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return {140, 18};
      }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
