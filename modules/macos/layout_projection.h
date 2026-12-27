#pragma once
#include <ladybyte/ui/layout_types.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ladybyte::ui::appkit_detail {
  struct Frame {
      float x{}, y{}, width{}, height{};
  };

  struct StackItem {
      Size desired;
      Insets margin;
      Box box;
      bool stretchCross = true;
  };

  inline Size stackSize(const std::vector<StackItem>& items, Orientation axis, float gap) {
    const bool vertical = axis == Orientation::Vertical;
    float main = 0, cross = 0;
    for (const auto& cell : items) {
      auto m = cell.margin;
      main +=
        vertical ? cell.desired.height + m.top + m.bottom : cell.desired.width + m.left + m.right;
      cross = std::max(cross,
        vertical ? cell.desired.width + m.left + m.right : cell.desired.height + m.top + m.bottom);
    }
    if (items.size() > 1) {
      main += gap * (items.size() - 1);
    }
    return vertical ? Size{cross, main} : Size{main, cross};
  }

  // The host follows the settled NSClipView viewport rather than the
  // NSScrollView's outer frame. In particular, a legacy vertical scroller
  // can reserve width after the document height changes.
  inline float rootWidth(float viewportWidth, Insets margin, const Box& box) {
    const float available = std::max(0.f, viewportWidth - margin.left - margin.right);
    // A root minimum is a preference when the physical viewport is narrower.
    // It must not force a wider document or a wider window.
    return std::min(available, box.limits.max.width);
  }

  struct RootLayout {
      Frame frame;
      Size document;
  };

  inline RootLayout rootLayout(Size viewport, Insets margin, const Box& box, float naturalHeight) {
    const float width = rootWidth(viewport.width, margin, box);
    const float height = box.expand
      ? std::clamp(std::max(naturalHeight, viewport.height - margin.top - margin.bottom),
          box.limits.min.height, box.limits.max.height)
      : naturalHeight;
    return {{margin.left, margin.top, width, height},
      {viewport.width, std::max(viewport.height, height + margin.top + margin.bottom)}};
  }

  /// Frame-based native projection. Never lets a child constraint resize the
  /// NSWindow. Only expanding children receive positive main-axis space;
  /// horizontal native controls can keep their intrinsic cross-axis heights.
  inline std::vector<Frame>
  stackFrames(const std::vector<StackItem>& cells, Size available, Orientation axis, float gap,
      Direction direction = Direction::LeftToRight) {
    const bool vertical = axis == Orientation::Vertical;
    const auto natural = stackSize(cells, axis, gap);
    const float main = vertical ? available.height : available.width;
    const float cross = vertical ? available.width : available.height;
    const float preferred = vertical ? natural.height : natural.width;
    float room = main - preferred;
    std::vector<float> lengths;
    lengths.reserve(cells.size());
    for (const auto& cell : cells) {
      lengths.push_back(vertical ? cell.desired.height : cell.desired.width);
    }
    // Distribute positive room subject to maximum bounds, or shrink only
    // flexible widths. A too-short vertical viewport is handled by the host scroll view.
    if (room > 0) {
      for (std::size_t pass = 0; pass <= cells.size() && room > 0.01f; ++pass) {
        std::size_t count = 0;
        for (std::size_t i = 0; i < cells.size(); ++i) {
          const auto max =
            vertical ? cells[i].box.limits.max.height : cells[i].box.limits.max.width;
          if (cells[i].box.expand && lengths[i] < max) {
            ++count;
          }
        }
        if (!count) {
          break;
        }
        const float share = room / count;
        for (std::size_t i = 0; i < cells.size(); ++i) {
          const auto max =
            vertical ? cells[i].box.limits.max.height : cells[i].box.limits.max.width;
          if (!cells[i].box.expand || lengths[i] >= max) {
            continue;
          }
          float extra = std::min(share, max - lengths[i]);
          lengths[i] += extra;
          room -= extra;
        }
      }
    } else if (room < 0 && !vertical) {
      float flexible = 0;
      for (std::size_t i = 0; i < cells.size(); ++i) {
        flexible += std::max(0.f, lengths[i] - cells[i].box.limits.min.width);
      }
      if (flexible > 0) {
        const float fraction = std::min(1.f, -room / flexible);
        for (std::size_t i = 0; i < cells.size(); ++i) {
          lengths[i] -= fraction * std::max(0.f, lengths[i] - cells[i].box.limits.min.width);
        }
      }
    }
    std::vector<Frame> result;
    result.reserve(cells.size());
    float cursor = 0;
    for (std::size_t i = 0; i < cells.size(); ++i) {
      const auto& c = cells[i];
      auto m = c.margin;
      const bool rtl = direction == Direction::RightToLeft;
      if (rtl) std::swap(m.left, m.right);
      const float before = vertical ? m.top : m.left, after = vertical ? m.bottom : m.right;
      const float near = vertical ? m.left : m.top, far = vertical ? m.right : m.bottom;
      const float extent = std::max(0.f, cross - near - far);
      const float min = vertical ? c.box.limits.min.width : c.box.limits.min.height;
      const float max = vertical ? c.box.limits.max.width : c.box.limits.max.height;
      const auto intrinsic = vertical ? c.desired.width : c.desired.height;
      const bool stretch = c.box.align == Align::Stretch && c.stretchCross;
      const float length = std::min(extent, std::clamp(stretch ? extent : intrinsic, min, max));
      float pos = near;
      if (c.box.align == Align::Center || (c.box.align == Align::Stretch && !stretch)) {
        pos += (extent - length) / 2;
      }
      if (c.box.align == Align::End) {
        pos += extent - length;
      }
      cursor += before;
      result.push_back(
        vertical ? Frame{pos, cursor, length, lengths[i]} : Frame{cursor, pos, lengths[i], length});
      if (rtl) result.back().x = available.width - result.back().x - result.back().width;
      cursor += lengths[i] + after + gap;
    }
    return result;
  }
}  // namespace ladybyte::ui::appkit_detail
