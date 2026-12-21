#pragma once
#include <ladybyte/ui/element.h>

namespace ladybyte::ui {
  /// Inclusive finite numeric bounds and keyboard increment.
  struct Range {
      double minimum = 0, maximum = 100, step = 1;
      bool operator==(const Range&) const = default;
  };

  /// New numeric value after user input.
  struct ValueChanged final : core::Event {
      explicit ValueChanged(double value)
        : value(value) {
      }

      double value;
  };

  /// A bounded value. Setters silently clamp to the current range.
  class LB_UI_API RangeControl : public Element {
    public:
      double value() const {
        return value_;
      }

      Range range() const {
        return range_;
      }

      /// Throws invalid_argument for nonfinite values.
      void setValue(double);
      /// Requires finite increasing bounds, finite span and positive finite step.
      void setRange(Range);

      void setRange(double minimum, double maximum, double step = 1) {
        setRange({minimum, maximum, step});
      }

    protected:
      explicit RangeControl(Type type)
        : Element(type) {
      }

      float fraction() const;
      void change(double);
      bool adjust(const Input&);
      void paintTrack(graphics::Canvas&, bool thumb) const;

    private:
      Range range_;
      double value_{};
  };
}  // namespace ladybyte::ui
