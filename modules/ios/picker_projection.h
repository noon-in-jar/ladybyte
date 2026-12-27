#pragma once
#include <ladybyte/ui/options.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ladybyte::ui::ios_detail {
  struct PickerRect {
      double x{}, y{}, width{}, height{};
      bool operator==(const PickerRect&) const = default;
  };

  /// Fit whole rows within the safe area, preferring below the anchor.
  /// This is independent of the application's layout and of UIKit objects.
  inline std::optional<PickerRect> pickerPlacement(PickerRect area, PickerRect anchor,
    std::size_t count, double rowHeight) {
    auto valid = [](PickerRect rect) {
      return std::isfinite(rect.x) && std::isfinite(rect.y)
        && std::isfinite(rect.width) && std::isfinite(rect.height)
        && std::isfinite(rect.x + rect.width) && std::isfinite(rect.y + rect.height)
        && rect.width > 0 && rect.height > 0;
    };
    if (!count || !valid(area) || !valid(anchor) || !std::isfinite(rowHeight) || rowHeight <= 0) return {};
    const double right = area.x + area.width, bottom = area.y + area.height;
    const double anchorBottom = anchor.y + anchor.height;
    if (anchor.x >= right || anchor.x + anchor.width <= area.x
        || anchor.y >= bottom || anchorBottom <= area.y) return {};
    const double below = std::max(0.0, bottom - std::max(area.y, anchorBottom));
    const double above = std::max(0.0, std::min(bottom, anchor.y) - area.y);
    const auto desired = std::min<std::size_t>(count, 8);
    // Compare row counts, not arbitrary height differences.
    auto rows = [&](double space) {
      return static_cast<std::size_t>(std::min<double>(desired, std::floor(space / rowHeight)));
    };
    const auto belowRows = rows(below), aboveRows = rows(above);
    const bool down = belowRows >= aboveRows;
    const auto visible = down ? belowRows : aboveRows;
    if (!visible) return {};
    const double width = std::min(area.width, std::max(160.0, anchor.width));
    const double height = visible * rowHeight;
    return PickerRect{std::clamp(anchor.x, area.x, right - width),
      down ? std::max(area.y, anchorBottom) : std::min(bottom, anchor.y) - height,
      width, height};
  }

  /// Mirror the already validated C++ selection model. Keep plain strings,
  /// not per-item native views or shaped layout objects. Replacements are
  /// staged and swapped only when optionsCommit arrives.
  class PickerProjection {
    public:
      void begin() { pending_ = {}; grouped_ = disabled_ = false; }
      void group(const std::string& label, bool disabled) {
        grouped_ = true;
        disabled_ = disabled;
        pending_.group(label);
      }
      void endGroup() { grouped_ = disabled_ = false; }
      void append(const std::string& label, bool disabled = false) {
        pending_.option(label, disabled || disabled_, grouped_);
      }
      void commit(int index) {
        if (index < -1 || index >= pending_.count())
          throw std::out_of_range("Invalid UIKit option commit");
        items_ = std::move(pending_);
        pending_ = {};
        selected_ = index;
      }
      void select(int index) {
        if (index < -1 || index >= count()) throw std::out_of_range("Invalid UIKit selection");
        selected_ = index;
      }
      int count() const { return items_.count(); }
      int rowCount() const { return items_.rowCount(); }
      int rowFor(int index) const { return items_.rowFor(index); }
      const detail::ChoiceRow& row(int index) const { return items_.row(index); }
      bool selectable(int index) const { return items_.selectable(index); }
      int selected() const { return selected_; }
      const std::string& label(int index) const { return items_.optionAt(index).label; }
      int first() const { return items_.first(); }
      int last() const { return items_.last(); }
      int initialHighlight() const { return items_.initial(selected_); }
      int advance(int current, int delta) const { return items_.advance(current, delta); }
    private:
      detail::ChoiceRows items_, pending_;
      bool grouped_{}, disabled_{};
      int selected_ = -1;
  };
}  // namespace ladybyte::ui::ios_detail
