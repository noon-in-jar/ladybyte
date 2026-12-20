#include <ladybyte/ui/context.h>

#include <algorithm>
#include <cmath>

namespace ladybyte::ui {
  Overlay& Context::openOverlay(OverlayKind kind, Rect rect) {
    if (overlay_) {
      throw std::logic_error("Dismiss the current overlay first");
    }
    if (!std::isfinite(rect.x) || !std::isfinite(rect.y) || !std::isfinite(rect.width)
      || !std::isfinite(rect.height) || rect.width <= 0 || rect.height <= 0) {
      throw std::invalid_argument("Invalid overlay rectangle");
    }
    overlay_.reset(new Overlay(kind, rect));
    overlay_->attach(this);
    if (root_) {
      forget(root_.get());
    }
    layoutDirty_ = paintDirty_ = true;
    return *overlay_;
  }

  void Context::closeOverlay() {
    if (!overlay_) {
      return;
    }
    if (dispatching_) {
      closing_ = true;
      return;
    }
    forget(overlay_.get());
    overlay_.reset();
    closing_ = false;
    invalidatePaint();
  }

  void Context::layoutOverlay() {
    auto r = overlay_->rect_;
    r.width = std::min(size_.width, r.width);
    r.height = std::min(size_.height, r.height);
    r.x = std::clamp(r.x, 0.f, size_.width - r.width);
    r.y = std::clamp(r.y, 0.f, size_.height - r.height);
    Size size{r.width, r.height};
    overlay_->measure({size, size}, text_);
    overlay_->arrange(r);
  }
}  // namespace ladybyte::ui
