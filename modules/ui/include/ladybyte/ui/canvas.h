#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
#include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>

#include <functional>

namespace ladybyte::ui {
  /// Custom leaf. Callbacks run synchronously on the UI thread.
  class Canvas final : public Element {
    public:
      /// Borrow the recorder for this call only. Balance any saves with restores.
      using Painter = std::function<void(graphics::Canvas&, Size)>;
      /// Map available content size (possibly unbounded) to intrinsic size.
      using Measure = std::function<Size(Size)>;

      /// Create an empty focusable drawing area.
      Canvas()
        : Element(Type::Canvas) {
      }

      /// Replace the drawing function and request a new frame.
      void setPainter(Painter painter) {
        painter_ = std::move(painter);
        invalidatePaint();
      }

      /// Replace intrinsic sizing and request layout.
      void setMeasure(Measure measure) {
        measure_ = std::move(measure);
        invalidateLayout();
      }

      /// Convert local drawing coordinates to context units.
      Vec2 localToGlobal(Vec2 point) const {
        auto r = content();
        return point + Vec2{r.x, r.y} - scroll_;
      }

      /// Convert a routed pointer position to drawing coordinates.
      Vec2 globalToLocal(Vec2 point) const {
        return point - localToGlobal({});
      }

      /// Paint the frame and clip local commands to the padded content area.
      void paint(graphics::Canvas& recorder) const override {
        paintFrame(recorder);
        if (!painter_) {
          return;
        }
        auto r = content();
        recorder.save();
        recorder.clipRect(r);
        recorder.translate(localToGlobal({}));
        painter_(recorder, {r.width, r.height});
        recorder.restore();
      }

    protected:
      bool onEvent(const Input& event) override {
        // This focusable custom drawing surface owns directional keyboard
        // input, like a browser canvas; Tab and all other focus navigation
        // policies still go through the Context.
        return (event.action == Action::KeyDown || event.action == Action::KeyUp)
          && event.key >= 1073741903u && event.key <= 1073741906u;
      }

      Size measureContent(Size available, text::TextLayoutEngine&) override {
        return measure_ ? measure_(available) : Size{};
      }

    private:
      Painter painter_;
      Measure measure_;
  };
}  // namespace ladybyte::ui

#endif
