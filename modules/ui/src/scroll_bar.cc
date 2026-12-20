#include <ladybyte/ui/scroll_bar.h>

#include <algorithm>

#include "control_keys.h"

namespace ladybyte::ui {
  Rect ScrollBar::thumb() const {
    if (!interactive()) {
      return {};
    }
    float view = length(parent_->content());
    float track = length(bounds_);
    float size = std::min(track, std::max(8.f, track * view / (view + limit())));
    float start = origin(bounds_) + (track - size) * along(parent_->scrollOffset()) / limit();
    return vertical() ? Rect{bounds_.x, start, bounds_.width, size}
                      : Rect{start, bounds_.y, size, bounds_.height};
  }

  void ScrollBar::paint(graphics::Canvas& recorder) const {
    if (!interactive()) {
      return;
    }
    paintFrame(recorder);
    recorder.drawRoundedRect(thumb(), 4, {style().foreground});
  }

  void ScrollBar::move(float pos) {
    auto offset = parent_->scrollOffset();
    (vertical() ? offset.y : offset.x) = pos;
    parent_->scrollTo(offset);
  }

  bool ScrollBar::onEvent(const Input& e) {
    if (e.action == Action::Up || e.action == Action::Cancel) {
      drag_.reset();
      return false;
    }
    if (!interactive()) {
      return false;
    }
    auto knob = thumb();
    float point = along(e.position);
    float pos = along(parent_->scrollOffset());
    float page = length(parent_->content());
    if (e.action == Action::Down) {
      drag_.reset();
      if (knob.contains(e.position)) {
        drag_ = point - origin(knob);
      } else {
        move(pos + (point < origin(knob) ? -page : page));
      }
      return true;
    }
    if (e.action == Action::Move && hasPointerCapture() && drag_) {
      auto travel = length(bounds_) - length(knob);
      if (travel > 0) {
        move((point - origin(bounds_) - *drag_) / travel * limit());
      }
      return true;
    }
    if (e.action != Action::KeyDown) {
      return false;
    }
    if (e.key == detail::home) {
      move(0);
    } else if (e.key == detail::end) {
      move(limit());
    } else if (e.key == 0x4000004b) {
      move(pos - page);
    } else if (e.key == 0x4000004e) {
      move(pos + page);
    } else if (e.key == (vertical() ? detail::up : detail::left)) {
      move(pos - 16);
    } else if (e.key == (vertical() ? detail::down : detail::right)) {
      move(pos + 16);
    } else {
      return false;
    }
    return true;
  }
}  // namespace ladybyte::ui
