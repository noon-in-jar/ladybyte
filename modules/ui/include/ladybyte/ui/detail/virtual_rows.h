#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace ladybyte::ui::detail {
  struct RowRange {
      std::size_t first{}, end{};
      std::size_t size() const { return end - first; }
  };

  // Geometry is independent of realized rows. Fixed rows need no per-item
  // storage; variable rows use a prefix index for logarithmic hit testing.
  class RowViewport {
    public:
      void fixed(std::size_t count, double height) {
        count_ = count;
        height_ = height;
        offsets_.clear();
        clamp();
      }

      void variable(const std::vector<double>& heights) {
        count_ = heights.size();
        offsets_.assign(1, 0);
        for (auto h : heights) {
          offsets_.push_back(offsets_.back() + h);
        }
        clamp();
      }

      double start(std::size_t index) const {
        return offsets_.empty() ? index * height_ : offsets_[index];
      }

      double total() const { return start(count_); }
      double offset() const { return offset_; }
      double height(std::size_t index) const { return start(index + 1) - start(index); }

      void viewport(double height) {
        viewport_ = std::max(0., height);
        clamp();
      }

      void scrollTo(double offset) {
        if (!std::isfinite(offset)) return;
        offset_ = offset;
        clamp();
      }

      void reveal(std::size_t index) {
        if (index >= count_) return;
        if (start(index) < offset_) scrollTo(start(index));
        else if (start(index + 1) > offset_ + viewport_)
          scrollTo(start(index + 1) - viewport_);
      }

      // Return the logical index at a content offset, or count at the end.
      std::size_t at(double position) const {
        if (!std::isfinite(position) || position < 0 || position >= total() || !count_) return count_;
        if (offsets_.empty()) return std::min(count_, static_cast<std::size_t>(position / height_));
        return static_cast<std::size_t>(std::upper_bound(offsets_.begin(), offsets_.end(), position)
          - offsets_.begin() - 1);
      }

      RowRange visible() const {
        if (!count_ || viewport_ <= 0 || total() <= 0) return {};
        auto first = at(offset_);
        double end = std::min(total(), offset_ + viewport_);
        auto last = offsets_.empty()
          ? static_cast<std::size_t>(std::ceil(end / height_))
          : static_cast<std::size_t>(std::lower_bound(offsets_.begin(), offsets_.end(), end)
              - offsets_.begin());
        return {first, std::min(count_, last)};
      }

    private:
      void clamp() { offset_ = std::clamp(offset_, 0., std::max(0., total() - viewport_)); }
      std::size_t count_{};
      double height_{}, viewport_{}, offset_{};
      std::vector<double> offsets_;
  };

  // A contiguous range maps to unique slots modulo its length. When scrolling
  // by one row, overlapping rows retain their payload; only entering rows
  // are rebuilt. No pooled payload owns an item or its event state.
  template<class T>
  class RecycledRows {
    public:
      void retain(RowRange range) {
        if (slots_.size() != range.size()) {
          std::vector<Slot> next(range.size());
          for (auto& slot : slots_) {
            if (slot.value && slot.index >= range.first && slot.index < range.end)
              next[slot.index % next.size()] = std::move(slot);
          }
          slots_.swap(next);
        }
        for (auto& slot : slots_) {
          if (slot.value && (slot.index < range.first || slot.index >= range.end))
            slot.value.reset();
        }
      }

      template<class Factory>
      const T& get(std::size_t index, Factory&& factory) {
        auto& slot = slots_[index % slots_.size()];
        if (!slot.value || slot.index != index) {
          slot.value.emplace(std::forward<Factory>(factory)(index));
          slot.index = index;
        }
        return *slot.value;
      }

      void clear() { slots_.clear(); }
      std::size_t slots() const { return slots_.size(); }

    private:
      struct Slot {
          std::size_t index{};
          std::optional<T> value;
      };
      std::vector<Slot> slots_;
  };
}
