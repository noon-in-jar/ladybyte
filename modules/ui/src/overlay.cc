#include <ladybyte/ui/context.h>
#include <ladybyte/ui/popup.h>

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
    if (dispatching_ || presenting_ || focus_.busy_ || core::EventDispatcher::dispatching()) {
      closing_ = true;
      invalidatePaint();
      return;
    }
    dismissChildren(*overlay_, DismissReason::ParentClosed);
    focus_.forget(*overlay_);
    forget(overlay_.get());
    overlay_.reset();
    closing_ = false;
    layoutDirty_ = true;
    invalidatePaint();
  }

  void Popup::open() {
    if (visible_ || dismissing_) {
      return;
    }
    exiting_ = false;
    anchorMissing_ = false;
    opening();
    Element::setVisible(true);
    if (focusOnOpen_) {
      enter();
    }
    if (visible_) {
      events.publish(Opened{});
    }
  }

  void Popup::dismiss(DismissReason why) {
    if (!visible_ || dismissing_) {
      return;
    }
    dismissing_ = true;
    exiting_ = deferExit_ && why != DismissReason::AnchorRemoved
      && why != DismissReason::ParentClosed && why != DismissReason::Detached;
    try {
      Element::setVisible(false);
    } catch (...) {
      dismissing_ = false;
      throw;
    }
    dismissing_ = false;
    events.publish(Closed{why});
  }

  void Context::dismissChildren(Element& root, DismissReason why) {
    auto nodes = focus_.nodes();
    for (auto it = nodes.rbegin(); it != nodes.rend(); ++it) {
      auto* popup = dynamic_cast<Popup*>(*it);
      if (!popup || (popup == &root && why != DismissReason::Detached)) {
        continue;
      }
      for (Element* p = popup; p; p = p->parent()) {
        if (p == &root) {
          popup->finishExit();
          popup->dismiss(why);
          break;
        }
      }
    }
  }

  void Context::registerDestination(std::string name, PortalDestination config) {
    destinations_.insert_or_assign(std::move(name), config);
    layoutDirty_ = paintDirty_ = true;
    focus_.refresh();
  }

  bool Context::removeDestination(const std::string& name) {
    if (name.empty() || !destinations_.erase(name)) {
      return false;
    }
    layoutDirty_ = paintDirty_ = true;
    focus_.refresh();
    return true;
  }

  const PortalDestination& Context::destination(const Portal& layer) const {
    auto it = destinations_.find(layer.destination_);
    return it == destinations_.end() ? destinations_.at("") : it->second;
  }

  void Portal::setDestination(std::string name) {
    destination_ = std::move(name);
    invalidateLayout();
    if (context_) {
      context_->focusManager().refresh();
    }
  }

  void Portal::setPriority(int value) {
    priority_ = value;
    front_ = 0;
    invalidateLayout();
    if (context_) {
      context_->focusManager().refresh();
    }
  }

  void Portal::bringToFront() {
    if (!context_) {
      return;
    }
    front_ = ++context_->front_;
    invalidateLayout();
    context_->focusManager().refresh();
  }

  void Portal::setInteractive(bool value) {
    interactive_ = value;
    invalidateLayout();
    if (context_) {
      context_->focusManager().refresh();
    }
  }

  bool Portal::acceptsInput() const {
    for (const Element* p = this; p; p = p->parent()) {
      if (!p->locallyVisible() || !p->enabled_) {
        return false;
      }
      auto* layer = dynamic_cast<const Portal*>(p);
      if (!layer) {
        continue;
      }
      if (layer->anchorMissing_) {
        return false;
      }
      if (!layer->modal()
        && (!layer->interactive_ || (context_ && !context_->destination(*layer).interactive))) {
        return false;
      }
    }
    return true;
  }

  bool Portal::acceptsPointer() const {
    return acceptsInput()
      && (modal() || (!passThrough_ && !context_->destination(*this).passThrough));
  }

  void Portal::setViewportPadding(float value) {
    if (!std::isfinite(value) || value < 0) {
      throw std::invalid_argument("Invalid viewport padding");
    }
    padding_ = value;
    invalidateLayout();
  }

  namespace {
    int modalDepth(const Portal& layer) {
      int depth = 0;
      for (auto* p = layer.parent(); p; p = p->parent()) {
        if (auto* ancestor = dynamic_cast<Portal*>(p); ancestor && ancestor->modal()) {
          ++depth;
        }
      }
      return depth;
    }
  }  // namespace

  bool Context::below(const Portal& a, const Portal& b) const {
    auto rank = [&](const Portal& layer) {
      return std::tuple{modalDepth(layer), layer.front_, destination(layer).order, layer.priority_};
    };
    return rank(a) < rank(b);
  }

  void Portal::place(Rect a, Size view, text::TextLayoutEngine& text, bool fixed) {
    using enum Placement;
    float left = std::min(padding_, view.width / 2), top = std::min(padding_, view.height / 2);
    Size maximum{view.width - 2 * left, view.height - 2 * top}, minimum{};
    if (fixed || matchWidth_) {
      minimum.width = maximum.width = std::clamp(a.width, 0.f, maximum.width);
    }
    if (fixed || matchHeight_) {
      minimum.height = maximum.height = std::clamp(a.height, 0.f, maximum.height);
    }
    auto [w, h] = measure({minimum, maximum}, text,{view.width,view.height});
    auto space = [&](Placement side) {
      switch (side) {
        case Top:
          return a.y - top - offset_.y;
        case Bottom:
          return view.height - top - a.y - a.height - offset_.y;
        case Left:
          return a.x - left - offset_.y;
        case Right:
          return view.width - left - a.x - a.width - offset_.y;
        default:
          return unbounded;
      }
    };
    auto vertical = [](Placement side) {
      return side == Top || side == Bottom;
    };
    auto overflow = [&](Placement side) {
      return (vertical(side) ? h : w) - space(side);
    };
    auto side = placement_;
    if (flip_ && overflow(side) > 0) {
      if (fallbacks_.empty()) {
        auto opposite = side == Top ? Bottom : side == Bottom ? Top : side == Left ? Right : Left;
        if (overflow(opposite) < overflow(side)) {
          side = opposite;
        }
      } else {
        for (auto next : fallbacks_) {
          if (overflow(next) < overflow(side)) {
            side = next;
          }
          if (overflow(side) <= 0) {
            break;
          }
        }
      }
    }
    if (fit_ && overflow(side) > 0) {
      auto limit = std::max(0.f, space(side));
      if (vertical(side)) {
        maximum.height = limit;
        minimum.height = std::min(minimum.height, limit);
      } else {
        maximum.width = limit;
        minimum.width = std::min(minimum.width, limit);
      }
      auto measured = measure({minimum, maximum}, text,{view.width,view.height});
      w = measured.width;
      h = measured.height;
    }
    float align = alignment_ == PlacementAlignment::Start ? 0.f
      : alignment_ == PlacementAlignment::End             ? 1.f
                                                          : .5f;
    float x = a.x + offset_.x, y = a.y + offset_.y;
    if (vertical(side)) {
      x += (a.width - w) * align;
      y = side == Bottom ? a.y + a.height + offset_.y : a.y - h - offset_.y;
    } else if (side == Left || side == Right) {
      x = side == Right ? a.x + a.width + offset_.y : a.x - w - offset_.y;
      y = a.y + (a.height - h) * align + offset_.x;
    } else if (side == Center) {
      x = (view.width - w) / 2 + offset_.x;
      y = (view.height - h) / 2 + offset_.y;
    }
    if (shift_) {
      x = std::clamp(x, left, std::max(left, view.width - left - w));
      y = std::clamp(y, top, std::max(top, view.height - top - h));
    }
    arrange({x, y, w, h});
  }

  void Context::layoutOverlays() {
    layers_.clear();
    auto nodes = focus_.nodes();
    // Resolve geometry independently of paint order. An anchor may belong to a
    // later sibling portal. A pending entry also breaks circular anchor chains.
    std::map<Portal*, bool> placed;
    auto layoutLayer = [&](auto& self, Portal* layer) -> bool {
      auto [it, fresh] = placed.emplace(layer, false);
      if (!fresh) {
        return it->second;
      }
      auto available = [&](Element* node, bool anchor) {
        for (auto* p = node; p; p = p->parent()) {
          if (!p->locallyVisible() || (anchor && !p->enabled_)) {
            return false;
          }
          if (auto* owner = dynamic_cast<Portal*>(p); owner && !self(self, owner)) {
            return false;
          }
        }
        return true;
      };
      if (!available(layer->parent(), false)) {
        return false;
      }
      if (!layer->visible_) {
        return layer->exiting_;
      }
      auto rect = layer->rect_;
      if (layer->anchor_) {
        auto* target = layer->anchor_();
        // Validate membership before dereferencing a borrowed resolver result.
        if (!target || std::ranges::find(nodes, target) == nodes.end()
          || !available(target, true)) {
          layer->anchorMissing_ = true;
          if (auto* popup = dynamic_cast<Popup*>(layer)) {
            popup->dismiss(DismissReason::AnchorRemoved);
          }
          return false;
        }
        rect = target->bounds();
      }
      layer->anchorMissing_ = false;
      layer->place(rect, size_, text_, layer == overlay_.get());
      it->second = true;
      return true;
    };
    for (auto* node : nodes) {
      auto* layer = dynamic_cast<Portal*>(node);
      if (layer && layoutLayer(layoutLayer, layer)) {
        layers_.push_back(layer);
      }
    }
    focus_.refresh();

    std::stable_sort(layers_.begin(), layers_.end(), [&](Portal* a, Portal* b) {
      return below(*a, *b);
    });
    auto ordered = layers_;
    // Promote descendants that sorted before an owner. Process outer owners first.
    for (auto* node : nodes) {
      auto* owner = dynamic_cast<Portal*>(node);
      if (!owner) {
        continue;
      }
      auto end = std::ranges::find(layers_, owner);
      if (end == layers_.end()) {
        continue;
      }
      std::stable_partition(layers_.begin(), end + 1, [&](Element* layer) {
        for (auto* p = layer->parent(); p; p = p->parent()) {
          if (p == owner) {
            return false;
          }
        }
        return true;
      });
    }
    // Move each modal branch as a unit above ordinary layers, in barrier order.
    for (auto* barrier : ordered) {
      if (!barrier->modal() || !barrier->acceptsInput()) {
        continue;
      }
      std::stable_partition(layers_.begin(), layers_.end(), [&](Element* layer) {
        for (auto* p = layer; p; p = p->parent()) {
          if (p == barrier) {
            return false;
          }
        }
        return true;
      });
    }
  }
}  // namespace ladybyte::ui
