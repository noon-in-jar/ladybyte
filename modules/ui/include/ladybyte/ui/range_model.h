#pragma once
#include <ladybyte/ui/contract.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ladybyte::ui::detail {
  /// Common bounded numeric model. Programmatic setters silently clamp;
  /// renderers provide presentation and dispatch committed user changes.
  class RangeModel {
    public:
      virtual ~RangeModel() = default;
      double value() const { return value_; }
      Range range() const { return range_; }

      void setRange(Range range) {
        if (!(range.minimum < range.maximum) || !std::isfinite(range.maximum - range.minimum)
          || !(range.step > 0) || !std::isfinite(range.step))
          throw std::invalid_argument("Invalid numeric range");
        const auto previous = value_;
        range_ = range;
        value_ = std::clamp(previous, range_.minimum, range_.maximum);
        rangeChanged(previous != value_);
      }

      void setRange(double minimum, double maximum, double step = 1) {
        setRange({minimum, maximum, step});
      }

      void setValue(double value) {
        if (!std::isfinite(value)) throw std::invalid_argument("Expected a finite value");
        value = std::clamp(value, range_.minimum, range_.maximum);
        if (value == value_) return;
        value_ = value;
        valueChanged();
      }

    protected:
      float fraction() const {
        return static_cast<float>((value_ - range_.minimum) / (range_.maximum - range_.minimum));
      }
      bool acceptUserValue(double value) {
        const auto previous = value_;
        setValue(value);
        return previous != value_;
      }
      virtual void rangeChanged(bool valueChanged) = 0;
      virtual void valueChanged() = 0;

    private:
      Range range_;
      double value_{};
  };
}  // namespace ladybyte::ui::detail
