#pragma once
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
