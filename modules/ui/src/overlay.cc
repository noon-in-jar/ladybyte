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

    overlay_->previous_ = focus_.focused();
    overlay_->entered_ = true;
    focus_.refresh();
    if (kind == OverlayKind::Popup) {
      focus_.clearFocus();
    }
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
    if (dispatching_ || focus_.busy_) {
      closing_ = true;
      invalidatePaint();
      return;
    }
    focus_.forget(*overlay_);
    forget(overlay_.get());
    overlay_.reset();
    closing_ = false;
    layoutDirty_ = true;
    invalidatePaint();
  }

  void Context::layoutOverlays() {
    layers_.clear();
    auto visit = [&](auto& self, Element* node) -> void {
      if (!node || !node->visible_) {
        return;
      }
      if (auto* layer = dynamic_cast<Portal*>(node)) {
        auto anchor = layer->rect_;
        if (layer->anchor_) {
          auto* target = layer->anchor_();
          if (!target || target->context_ != this) {
            return;
          }
          for (auto* p = target; p; p = p->parent_) {
            if (!p->visible_ || !p->enabled_) {
              return;
            }
          }
          anchor = target->bounds();
        }
        Size maximum = size_;
        if (layer == overlay_.get()) {
          maximum = {std::min(anchor.width, size_.width), std::min(anchor.height, size_.height)};
        }
        auto [w, h] = layer->measure({layer == overlay_.get() ? maximum : Size{}, maximum}, text_);
        float x = anchor.x, y = anchor.y;
        auto side = layer->placement_;
        auto choose = [](float start, float extent, float span, float available, bool after) {
          float before = start, beyond = available - start - extent;
          if (after && beyond < span && before > beyond) {
            after = false;
          } else if (!after && before < span && beyond > before) {
            after = true;
          }
          return after ? start + extent : start - span;
        };
        if (side == Placement::Bottom || side == Placement::Top) {
          y = choose(y, anchor.height, h, size_.height, side == Placement::Bottom);
        } else if (side == Placement::Left || side == Placement::Right) {
          x = choose(x, anchor.width, w, size_.width, side == Placement::Right);
        } else if (side == Placement::Center) {
          x = (size_.width - w) / 2;
          y = (size_.height - h) / 2;
        }
        layer->arrange(
          {std::clamp(x, 0.f, size_.width - w), std::clamp(y, 0.f, size_.height - h), w, h});
        layers_.push_back(layer);
      }
      if (auto* panel = dynamic_cast<Panel*>(node)) {
        for (auto& child : panel->children_) {
          self(self, child.get());
        }
      }
    };
    visit(visit, root_.get());
    visit(visit, overlay_.get());
    // Later nonmodal siblings must not intercept a modal dialog's input.
    if (auto* trap = dynamic_cast<Portal*>(focus_.trap_); trap && trap->modal()) {
      std::stable_partition(layers_.begin(), layers_.end(), [trap](Element* layer) {
        for (auto* p = layer; p; p = p->parent()) {
          if (p == trap) return false;
        }
        return true;
      });
    }
  }
}  // namespace ladybyte::ui
