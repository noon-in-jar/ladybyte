#include <ladybyte/ui/context.h>
#include <ladybyte/ui/panel.h>
#include <ladybyte/ui/scroll_bar.h>

#include <algorithm>

#include "layout.h"

namespace ladybyte::ui {
  using namespace detail;

  namespace {
    // Work in main and cross axes for both box orientations.
    struct Axes {
        Orientation orientation;

        Size operator()(Size s) const {
          return orientation == Orientation::Horizontal ? s : Size{s.height, s.width};
        }

        Insets edges(Insets p) const {
          return orientation == Orientation::Horizontal ? p
                                                        : Insets{p.top, p.left, p.bottom, p.right};
        }
    };
  }  // namespace

  Panel::Panel(Orientation o, float spacing)
    : Element(Type::Panel),
      orientation_(o),
      spacing_(spacing) {
  }

  Panel::~Panel() = default;

  ScrollBar* Panel::automaticBar(Orientation axis) {
    auto& bar = axis == Orientation::Vertical ? autoVertical_ : autoHorizontal_;
    if (!bar) {
      bar = std::make_unique<ScrollBar>(axis);
      // Overlay tracks do not cause layout feedback and keep the panel width.
      bar->setOverlay(true);
      bar->setFocusable(false);
      bar->parent_ = this;
      bar->attach(context_);
    }
    return bar.get();
  }

  void Panel::setOrientation(Orientation axis) {
    if (axis != Orientation::Vertical && axis != Orientation::Horizontal)
      throw std::invalid_argument("Invalid panel orientation");
    if (orientation_ == axis) return;
    orientation_ = axis;
    invalidateLayout();
  }

  void Panel::attach(Context* c) {
    Element::attach(c);
    if (autoHorizontal_) autoHorizontal_->attach(c);
    if (autoVertical_) autoVertical_->attach(c);
    for (auto& child : children_) {
      child->attach(c);
    }
  }

  void Panel::checkOwnership() const {
    // Managed branches have borrowed records that must be removed together.
    // Overlays have a separate root and remain independently editable.
    if (!context_ || !context_->driver_ || context_->updating_) {
      return;
    }
    const Element* root = this;
    while (root->parent_) {
      root = root->parent_;
    }
    if (root == context_->root_.get()) {
      throw std::logic_error("Change managed children through the update driver");
    }
  }

  void Panel::checkChild(const Element* child) const {
    checkOwnership();
    if (!child || child->parent_ || child->context_) {
      throw std::invalid_argument("Expected detached child");
    }
    for (const Element* p = this; p; p = p->parent_) {
      if (p == child) {
        throw std::invalid_argument("Tree cycle");
      }
    }
  }

  Element& Panel::add(std::unique_ptr<Element>&& child) {
    checkChild(child.get());
    children_.push_back(std::move(child));
    auto& added = *children_.back();
    added.parent_ = this;
    added.attach(context_);
    if (context_ && (added.autoFocus() || dynamic_cast<Panel*>(&added) || context_->focus_.trap_)) {
      context_->focus_.refresh();
    }
    invalidateLayout();
    return added;
  }

  std::unique_ptr<Element> Panel::remove(Element& child) {
    auto it = std::ranges::find_if(children_, [&](auto& p) {
      return p.get() == &child;
    });
    if (it == children_.end()) {
      return {};
    }
    checkOwnership();
    if (context_) {
      context_->checkMutation();
      context_->dismissChildren(child, DismissReason::Detached);
      context_->focus_.forget(child);
      context_->forget(&child);
      it = std::ranges::find_if(children_, [&](auto& p) {
        return p.get() == &child;
      });
    }
    auto result = std::move(*it);
    children_.erase(it);
    child.parent_ = nullptr;
    child.attach(nullptr);
    invalidateLayout();
    return result;
  }

  void Panel::moveChild(Element& child, std::size_t index) {
    checkOwnership();
    if (context_) {
      context_->checkMutation();
    }
    if (!reorder(child, index)) return;
    if (context_ && context_->focus_.trap_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
  }

  Size Panel::measureContent(Size max, text::TextLayoutEngine& text) {
    Axes axes{orientation_};
    const float spacing = style().gap.value_or(spacing_);
    auto heading = Element::measureContent(max, text);
    Size total{};
    bool first = true;
    for (auto& child : children_) {
      if (!child->visible_ || dynamic_cast<Portal*>(child.get())) {
        continue;
      }
      auto margin = child->style().margin.value_or(child->box_.margin);
      auto size = axes(outer(child->measure({{}, inset(max, margin)}, text), margin));
      if (dynamic_cast<ScrollBar*>(child.get())) {
        continue;
      }
      total.width += size.width + (first ? 0 : spacing);
      total.height = std::max(total.height, size.height);
      first = false;
    }
    auto body = axes(total);
    return {std::max(body.width, heading.width), body.height + heading.height};
  }

  Rect Panel::content() const {
    auto view = Element::content();
    view.width = inner(view.width, gutters_.width);
    view.height = inner(view.height, gutters_.height);
    return view;
  }

  void Panel::arrange(Rect r) {
    bounds_ = r;
    gutters_ = {};
    ScrollBar *vertical = nullptr, *horizontal = nullptr;
    bool manualVertical = false, manualHorizontal = false;
    for (auto& child : children_) {
      if (auto* bar = dynamic_cast<ScrollBar*>(child.get())) {
        bar->arrange({});
        const bool v = bar->orientation() == Orientation::Vertical;
        (v ? manualVertical : manualHorizontal) = true;
        if (bar->visible_) (v ? vertical : horizontal) = bar;
      }
    }
    if (autoVertical_) autoVertical_->arrange({});
    if (autoHorizontal_) autoHorizontal_->arrange({});
    const auto full = Element::content();
    // Window tracks belong to the safe client viewport, not to the root's
    // CSS padding/border. Nested overlay tracks sit at their own inner border.
    const Rect overlayArea = context_ && context_->root_.get() == this ? r : paddingBox();
    const auto scrollbarWidth = style().scrollbarWidth;
    const float automaticThickness = scrollbarWidth == ScrollbarWidth::Thin ? 6.f : 12.f;
    float width = 0, height = 0;
    // Explicit children take precedence and keep their authored gutter.
    // Automatic tracks are created only when the axis actually overflows.
    if (scrolling_ && scrollbarWidth != ScrollbarWidth::None) {
      for (int pass = 0; pass < 2; ++pass) {
        if (scrollsVertically() && (vertical || !manualVertical)
          && extent_.height > content().height) {
          if (!vertical) vertical = automaticBar(Orientation::Vertical);
          const bool automatic = vertical == autoVertical_.get();
          width = automatic ? std::min(overlayArea.width, automaticThickness)
                            : std::min(full.width, vertical->desired().width);
          if (!vertical->overlay()) gutters_.width = width;
        }
        if (scrollsHorizontally() && (horizontal || !manualHorizontal)
          && extent_.width > content().width) {
          if (!horizontal) horizontal = automaticBar(Orientation::Horizontal);
          const bool automatic = horizontal == autoHorizontal_.get();
          height = automatic ? std::min(overlayArea.height, automaticThickness)
                             : std::min(full.height, horizontal->desired().height);
          if (!horizontal->overlay()) gutters_.height = height;
        }
      }
    }
    Rect vTrack{}, hTrack{};
    if (width > 0) {
      const auto area = vertical == autoVertical_.get() ? overlayArea : full;
      vTrack = {area.x + area.width - width, area.y, width, area.height};
    }
    if (height > 0) {
      const auto area = horizontal == autoHorizontal_.get() ? overlayArea : full;
      hTrack = {area.x, area.y + area.height - height, area.width, height};
    }
    // Reserve the shared corner only if tracks actually intersect. Mixed
    // automatic/manual tracks may be in different rectangles.
    if (!vTrack.empty() && !hTrack.empty()
      && vTrack.x < hTrack.x + hTrack.width && hTrack.x < vTrack.x + vTrack.width
      && vTrack.y < hTrack.y + hTrack.height && hTrack.y < vTrack.y + vTrack.height) {
      vTrack.height = std::max(0.f, hTrack.y - vTrack.y);
      hTrack.width = std::max(0.f, vTrack.x - hTrack.x);
    }
    if (width > 0) vertical->arrange(vTrack);
    if (height > 0) horizontal->arrange(hTrack);
    Element::arrange(r);
    Axes axes{orientation_};
    const float spacing = style().gap.value_or(spacing_);
    auto [x, y, w, h] = content();
    x -= scroll_.x;
    y += layout_.size.height - scroll_.y;
    auto available = axes({w + limit_.x, inner(h + limit_.y, layout_.size.height)});
    float remaining = available.width;
    int expand = 0, count = 0;
    for (auto& child : children_) {
      if (!child->visible_ || dynamic_cast<Portal*>(child.get()) || dynamic_cast<ScrollBar*>(child.get())) {
        continue;
      }
      remaining -= axes(outer(child->desired_, child->arrangedBox_.margin)).width;
      if (count++) {
        remaining -= spacing;
      }
      if (child->arrangedBox_.expand) {
        ++expand;
      }
    }
    float cursor = 0;
    for (auto& child : children_) {
      if (!child->visible_ || dynamic_cast<Portal*>(child.get()) || dynamic_cast<ScrollBar*>(child.get())) {
        continue;
      }
      auto box = child->arrangedBox_;
      auto margin = axes.edges(box.margin);
      auto size = axes(child->desired_);
      auto maximum = axes(box.limits.max);
      if (box.expand) {
        float extra =
          std::min(std::max(0.f, remaining) / expand, std::max(0.f, maximum.width - size.width));
        size.width += extra;
        remaining -= extra;
        --expand;
      }
      float cross = inner(available.height, margin.top + margin.bottom);
      if (box.align == Align::Stretch) {
        size.height = std::min(maximum.height, cross);
      }
      float gap = cross - size.height;
      float offset = box.align == Align::Center ? gap / 2 : box.align == Align::End ? gap : 0;
      cursor += margin.left;
      auto pos = axes({cursor, margin.top + offset});
      auto physical = axes(size);
      child->arrange({x + pos.width, y + pos.height, physical.width, physical.height});
      cursor += size.width + margin.right + spacing;
    }
  }

  void Panel::paint(graphics::Canvas& c) const {
    Element::paint(c);
    c.save();
    c.clipRect(content());
    for (auto& child : children_) {
      if (child->visible_ && !dynamic_cast<Portal*>(child.get()) && !dynamic_cast<ScrollBar*>(child.get())) {
        child->paint(c);
      }
    }
    c.restore();
    for (auto& child : children_) {
      if (child->visible_ && dynamic_cast<ScrollBar*>(child.get())) child->paint(c);
    }
    if (autoHorizontal_) autoHorizontal_->paint(c);
    if (autoVertical_) autoVertical_->paint(c);
  }

  Element* Panel::hit(Vec2 p) {
    if (visible_ && enabled_) {
      if (autoVertical_) if (auto* target = autoVertical_->hit(p)) return target;
      if (autoHorizontal_) if (auto* target = autoHorizontal_->hit(p)) return target;
      for (auto& child : children_) {
        if (auto* bar = dynamic_cast<ScrollBar*>(child.get())) {
          if (auto* target = bar->hit(p)) return target;
        }
      }
    }
    if (!visible_ || !enabled_ || !content().contains(p)) {
      return Element::hit(p);
    }
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
      if (dynamic_cast<Portal*>(it->get())) continue;
      if (auto* target = (*it)->hit(p)) {
        return target;
      }
    }
    return Element::hit(p);
  }
}  // namespace ladybyte::ui
