#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/range_model.h>
#include <ladybyte/ui/widget_events.h>

namespace ladybyte::ui {
  /// A bounded value. Setters silently clamp to the current range.
  class LB_UI_API RangeControl : public Element, public detail::RangeModel {
    protected:
      explicit RangeControl(Type type)
        : Element(type) {
      }

      void change(double);
      bool adjust(const Input&);
      void paintTrack(graphics::Canvas&, bool thumb) const;

    private:
      void rangeChanged(bool changed) override;
      void valueChanged() override;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
