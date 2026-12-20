#include <ladybyte/ui/context.h>
#include <ladybyte/ui/element.h>

#include <algorithm>
#include <cmath>

#include "layout.h"

namespace ladybyte::ui {
  using namespace detail;

  State Element::state() const {
    bool disabled = false;
    for (auto* p = this; p; p = p->parent_) {
      disabled |= !p->enabled_;
    }
    return {context_ && context_->hover_ == this,
      context_ && context_->capture_ == this,
      context_ && context_->focus_ == this,
      disabled, checked()};
  }

  Style Element::style() const {
    auto s = context_ ? context_->theme_.resolve(type_, state()) : Theme{}.resolve(type_, state());
    if (context_) {
      auto it = context_->styles_.find(type_);
      if (it != context_->styles_.end()) {
        it->second.apply(s);
      }
      for (const auto& [name, rule] : context_->classes_) {
        if (std::ranges::contains(classes_, name)) {
          rule.apply(s);
        }
      }
      for (const auto& [name, rule] : context_->ids_) {
        if (id_ == name) {
          rule.apply(s);
        }
      }
    }
    css_.apply(s);
    if (font_) {
      s.font = *font_;
    }
    if (scrollable_) {
      s.scrollable = *scrollable_;
    }
    if (padding_) {
      s.padding = *padding_;
    }
    if (background_) {
      s.background = *background_;
    }
    return s;
  }

  void Element::setId(std::string id) {
    id_ = std::move(id);
    invalidateLayout();
  }

  void Element::setClasses(std::vector<std::string> classes) {
    classes_ = std::move(classes);
    invalidateLayout();
  }

  void Element::attach(Context* c) {
    context_ = c;
  }

  void Element::invalidateLayout() {
    if (context_) {
      context_->layoutDirty_ = true;
    }
    invalidatePaint();
  }

  void Element::invalidatePaint() {
    if (context_) {
      context_->invalidatePaint();
    }
  }

  void Element::setBox(Box b) {
    auto [lo, hi] = b.limits;
    if (!(lo.width >= 0 && lo.height >= 0 && hi.width >= lo.width && hi.height >= lo.height)) {
      throw std::invalid_argument("Invalid size limits");
    }
    box_ = b;
    invalidateLayout();
  }

  void Element::setPadding(Insets p) {
    padding_ = p;
    invalidateLayout();
  }

  void Element::setBackground(Color c) {
    background_ = c;
    invalidatePaint();
  }

  void Element::setVisible(bool value) {
    visible_ = value;
    if (!value && context_) {
      context_->forget(this);
    }
    invalidateLayout();
  }

  void Element::setEnabled(bool value) {
    enabled_ = value;
    if (!value && context_) {
      context_->forget(this);
    }
    invalidatePaint();
  }

  Size Element::measure(Constraints c, text::TextLayoutEngine& text) {
    auto s = style();
    arrangedBox_ = box_;
    auto& limits = arrangedBox_.limits;
    if (s.width) {
      limits.min.width = limits.max.width = *s.width;
    }
    if (s.height) {
      limits.min.height = limits.max.height = *s.height;
    }
    if (s.margin) {
      arrangedBox_.margin = *s.margin;
    }
    scrolling_ = s.scrollable;
    auto max = inset(constrain(c.max, limits), s.padding);
    if (scrolling_) {
      max = {unbounded, unbounded};
    }
    extent_ = measureContent(max, text);
    desired_ = constrain(constrain(outer(extent_, s.padding), limits), c);
    return desired_;
  }

  void Element::arrange(Rect r) {
    bounds_ = r;
    auto view = content();
    limit_ = scrolling_ ? Vec2{inner(extent_.width, view.width), inner(extent_.height, view.height)}
                        : Vec2{};
    scroll_.x = std::min(scroll_.x, limit_.x);
    scroll_.y = std::min(scroll_.y, limit_.y);
  }

  Rect Element::content() const {
    auto p = style().padding;
    auto [x, y, w, h] = bounds_;
    auto size = inset({w, h}, p);
    return {x + p.left, y + p.top, size.width, size.height};
  }

  void Element::paintFrame(graphics::Canvas& canvas) const {
    auto s = style();
    if (s.background.alpha) {
      canvas.drawRoundedRect(bounds_, s.radius, {s.background});
    }
    if (s.borderWidth > 0) {
      auto [x, y, w, h] = bounds_;
      auto b = s.borderWidth;
      canvas.drawRoundedRect({x + b / 2, y + b / 2, w - b, h - b},
        s.radius,
        {s.border, b, graphics::PaintStyle::Stroke});
    }
  }

  void Element::paint(graphics::Canvas& canvas) const {
    paintFrame(canvas);
    auto s = style();
    if (!text_.empty()) {
      auto r = content();
      float dx = type_ == Type::Button ? inner(r.width, layout_.size.width) / 2 : 0;
      float dy = type_ == Type::Panel || type_ == Type::Toolbar
        ? 0
        : inner(r.height, layout_.size.height) / 2;
      canvas.save();
      canvas.clipRect(r);
      canvas.drawText(layout_, {r.x + dx - scroll_.x, r.y + dy - scroll_.y}, s.foreground);
      canvas.restore();
    }
  }

  void Element::setScrollable(bool enabled) {
    scrollable_ = enabled;
    invalidateLayout();
  }

  bool Element::scrollTo(Vec2 offset) {
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) {
      throw std::invalid_argument("Invalid scroll offset");
    }
    Vec2 next{std::clamp(offset.x, 0.f, limit_.x), std::clamp(offset.y, 0.f, limit_.y)};
    if (next == scroll_) {
      return false;
    }
    scroll_ = next;
    invalidateLayout();
    return true;
  }

  bool Element::deliver(const Input& e) {
    events.publish(e);
    if (e.action == Action::Wheel && scrolling_ && scrollTo(scroll_ + e.delta)) {
      return true;
    }
    return onEvent(e);
  }

  Element* Element::hit(Vec2 p) {
    return visible_ && enabled_ && interactive() && bounds_.contains(p) ? this : nullptr;
  }

  void Element::setText(std::string s) {
    text_ = std::move(s);
    invalidateLayout();
  }

  void Element::setFont(text::FontDescriptor f) {
    font_ = std::move(f);
    invalidateLayout();
  }

  Size Element::measureContent(Size max, text::TextLayoutEngine& engine) {
    if (text_.empty()) {
      layout_ = {};
      return {};
    }
    layout_ = engine.layout(text_, style().font, max.width == unbounded ? -1 : max.width);
    return layout_.size;
  }
}  // namespace ladybyte::ui
