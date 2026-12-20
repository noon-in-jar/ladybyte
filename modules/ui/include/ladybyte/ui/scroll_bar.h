#pragma once
#include <ladybyte/ui/element.h>

namespace ladybyte::ui {
  /// Fixed track on a scrollable parent Panel. Uses its live offset and extent.
  class LB_UI_API ScrollBar final : public Element {
    public:
      /// Place a vertical track on the right or a horizontal track at the bottom.
      explicit ScrollBar(Orientation axis = Orientation::Vertical)
        : Element(Type::ScrollBar),
          axis_(axis) {
      }

      /// Choose the parent's scroll axis.
      void setOrientation(Orientation axis) {
        axis_ = axis;
        invalidateLayout();
      }

      /// Current axis.
      Orientation orientation() const {
        return axis_;
      }

      /// Draw above the viewport instead of reserving a gutter.
      void setOverlay(bool value) {
        overlay_ = value;
        invalidateLayout();
      }

      /// True for an overlaid track.
      bool overlay() const {
        return overlay_;
      }

      /// Thumb in context coordinates. Empty when content fits.
      Rect thumb() const;

      bool interactive() const override {
        return parent_ && !bounds_.empty() && limit() > 0;
      }

      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return {12, 12};
      }

    private:
      bool vertical() const {
        return axis_ == Orientation::Vertical;
      }

      float along(Vec2 v) const {
        return vertical() ? v.y : v.x;
      }

      float length(Rect r) const {
        return vertical() ? r.height : r.width;
      }

      float origin(Rect r) const {
        return vertical() ? r.y : r.x;
      }

      float limit() const {
        return along(parent_->scrollLimit());
      }

      void move(float);
      Orientation axis_;
      bool overlay_{};
      std::optional<float> drag_;
  };
}  // namespace ladybyte::ui
