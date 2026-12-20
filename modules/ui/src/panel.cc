#include <ladybyte/ui/context.h>
#include <ladybyte/ui/panel.h>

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

  void Panel::attach(Context* c) {
    Element::attach(c);
    for (auto& child : children_) {
      child->attach(c);
    }
  }

  void Panel::checkChild(const Element* child) const {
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
    if (context_) {
      context_->checkMutation();
      context_->forget(&child);
    }
    auto result = std::move(*it);
    children_.erase(it);
    child.parent_ = nullptr;
    child.attach(nullptr);
    invalidateLayout();
    return result;
  }

  Size Panel::measureContent(Size max, text::TextLayoutEngine& text) {
    Axes axes{orientation_};
    auto heading = Element::measureContent(max, text);
    Size total{};
    bool first = true;
    for (auto& child : children_) {
      if (!child->visible_) {
        continue;
      }
      auto margin = child->style().margin.value_or(child->box_.margin);
      auto size = axes(outer(child->measure({{}, inset(max, margin)}, text), margin));
      total.width += size.width + (first ? 0 : spacing_);
      total.height = std::max(total.height, size.height);
      first = false;
    }
    auto body = axes(total);
    return {std::max(body.width, heading.width), body.height + heading.height};
  }

  void Panel::arrange(Rect r) {
    Element::arrange(r);
    Axes axes{orientation_};
    auto [x, y, w, h] = content();
    x -= scroll_.x;
    y += layout_.size.height - scroll_.y;
    auto available = axes({w + limit_.x, inner(h + limit_.y, layout_.size.height)});
    float remaining = available.width;
    int expand = 0, count = 0;
    for (auto& child : children_) {
      if (!child->visible_) {
        continue;
      }
      remaining -= axes(outer(child->desired_, child->arrangedBox_.margin)).width;
      if (count++) {
        remaining -= spacing_;
      }
      if (child->arrangedBox_.expand) {
        ++expand;
      }
    }
    float cursor = 0;
    for (auto& child : children_) {
      if (!child->visible_) {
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
      cursor += size.width + margin.right + spacing_;
    }
  }

  void Panel::paint(graphics::Canvas& c) const {
    Element::paint(c);
    c.save();
    c.clipRect(content());
    for (auto& child : children_) {
      if (child->visible_) {
        child->paint(c);
      }
    }
    c.restore();
  }

  Element* Panel::hit(Vec2 p) {
    if (!visible_ || !enabled_ || !content().contains(p)) {
      return Element::hit(p);
    }
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
      if (auto* target = (*it)->hit(p)) {
        return target;
      }
    }
    return Element::hit(p);
  }
}  // namespace ladybyte::ui
