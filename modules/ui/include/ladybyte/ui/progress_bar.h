#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/range.h>

namespace ladybyte::ui {
  /// Passive progress indicator; unknown progress is explicitly opt-in.
  class LB_UI_API ProgressBar final : public RangeControl {
    public:
      ProgressBar()
        : RangeControl(Type::ProgressBar) {
      }

      bool interactive() const override {
        return false;
      }

      bool indeterminate() const { return indeterminate_; }
      void setIndeterminate(bool);
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return {140, 10};
      }
    private:
      bool indeterminate_{};
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
