#pragma once
#include <ladybyte/ui/layout.h>
#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/graphics/canvas.h>

#include <algorithm>

namespace ladybyte::ui::detail {
  void paintCornerBackground(graphics::Canvas&,Rect,const Frame&,Color);
  inline float inner(float size, float edges) {
    return std::max(0.f, size - edges);
  }

  inline Size inset(Size size, Insets p) {
    return {inner(size.width, p.left + p.right), inner(size.height, p.top + p.bottom)};
  }

  inline Size outer(Size size, Insets p) {
    return {size.width + p.left + p.right, size.height + p.top + p.bottom};
  }

  inline Size constrain(Size s, Constraints c) {
    return {std::clamp(s.width, c.min.width, c.max.width),
      std::clamp(s.height, c.min.height, c.max.height)};
  }

}  // namespace ladybyte::ui::detail
