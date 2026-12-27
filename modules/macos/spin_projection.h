#pragma once
#include "layout_projection.h"

namespace ladybyte::ui::appkit_detail {
  struct SpinFrames {
      Frame field, stepper;
  };

  inline Size spinPreferredSize(Size field, Size stepper) {
    return {std::max(90.f, field.width) + 4.f + std::max(18.f, stepper.width),
      std::max({22.f, field.height, stepper.height})};
  }

  /// Keep the native stepper at the trailing edge. The editable field takes
  /// remaining width, with no constraints propagating to the host window.
  inline SpinFrames spinFrames(Size available, Size field, Size stepper) {
    const float w = std::max(0.f, available.width);
    const float h = std::max(0.f, available.height);
    const float sw = std::min(w, std::max(18.f, stepper.width));
    const float gap = std::min(4.f, w - sw);
    const float fw = w - sw - gap;
    const float fh = std::min(h, std::max(22.f, field.height));
    const float sh = std::min(h, std::max(22.f, stepper.height));
    return {{0, (h - fh) / 2, fw, fh}, {w - sw, (h - sh) / 2, sw, sh}};
  }

  // NSStepper is a direction input, not a second numeric model.
  inline int spinDirection(double position) {
    return position == -1 ? -1 : position == 1 ? 1 : 0;
  }
}
