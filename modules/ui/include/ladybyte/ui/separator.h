#pragma once
#ifdef LB_UI_WEB
  #include <ladybyte/ui/detail/web_widgets.h>
#else
#include <ladybyte/ui/element.h>

namespace ladybyte::ui {
  /// A noninteractive rule. Use Vertical between toolbar items.
  class LB_UI_API Separator final : public Element {
    public:
      explicit Separator(Orientation orientation = Orientation::Horizontal)
        : Element(Type::Separator),
          orientation_(orientation) {
      }

      bool interactive() const override {
        return false;
      }

      Orientation orientation() const {
        return orientation_;
      }

      void setOrientation(Orientation orientation) {
        orientation_ = orientation;
        invalidateLayout();
      }

      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      Orientation orientation_;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB
