#pragma once
#include <ladybyte/ui/range.h>

namespace ladybyte::ui {
  /// Determinate read-only horizontal progress indicator.
  class ProgressBar final : public RangeControl {
    public:
      ProgressBar()
        : RangeControl(Type::ProgressBar) {
      }

      bool interactive() const override {
        return false;
      }

      void paint(graphics::Canvas& c) const override {
        paintTrack(c, false);
      }

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return {140, 10};
      }
  };
}  // namespace ladybyte::ui
