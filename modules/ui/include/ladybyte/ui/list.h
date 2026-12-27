#pragma once
#include <ladybyte/ui/semantic.h>
#include <ladybyte/ui/detail/virtual_rows.h>

#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ladybyte::ui {
  /// Visible window for a large data-driven list. Owns only the row payloads
  /// within the current viewport; overlapping rows remain cached on scrolling.
  /// The app supplies scroll input and mounts semantic Li descriptions for the
  /// visible indices. It must not build widgets for all source rows first.
  template<class Payload>
  class VirtualListWindow {
    public:
      using Range = detail::RowRange;

      void fixed(std::size_t count, double height) {
        if (!std::isfinite(height) || height <= 0 ||
            !std::isfinite(height * double(count)))
          throw std::invalid_argument("Invalid list row height or total extent");
        count_ = count;
        viewport_.fixed(count, height);
        clearRows();
      }

      void variable(const std::vector<double>& heights) {
        double total = 0;
        for (auto height : heights) {
          if (!std::isfinite(height) || height <= 0 || !std::isfinite(total + height))
            throw std::invalid_argument("Invalid list row height or total extent");
          total += height;
        }
        count_ = heights.size();
        viewport_.variable(heights);
        clearRows();
      }

      void viewport(double height) {
        if (!std::isfinite(height) || height < 0) throw std::invalid_argument("Invalid list viewport height");
        viewport_.viewport(height);
        retain();
      }
      void scrollTo(double offset) { viewport_.scrollTo(offset); retain(); }
      void reveal(std::size_t index) { viewport_.reveal(index); retain(); }
      std::size_t count() const { return count_; }
      double offset() const { return viewport_.offset(); }
      double total() const { return viewport_.total(); }
      double start(std::size_t index) const {
        if (index > count_) throw std::out_of_range("List row index");
        return viewport_.start(index);
      }
      Range visible() const { return viewport_.visible(); }
      std::size_t slots() const { return rows_.slots(); }

      template<class Factory>
      const Payload& row(std::size_t index, Factory&& factory) {
        auto r = visible();
        if (index < r.first || index >= r.end) throw std::out_of_range("Non-visible list row");
        return rows_.get(index, std::forward<Factory>(factory));
      }

      // Call when source contents change without resetting their geometry.
      void clearRows() { rows_.clear(); retain(); }

    private:
      void retain() { rows_.retain(visible()); }
      detail::RowViewport viewport_;
      detail::RecycledRows<Payload> rows_;
      std::size_t count_{};
  };
}

namespace ladybyte::ui {
  /// Table rows reuse the fixed/variable visible-window and recycling model.
  /// Keep an explicit Colgroup so the track count stays constant as rows change.
  template<class Payload> using VirtualTableWindow = VirtualListWindow<Payload>;
}
