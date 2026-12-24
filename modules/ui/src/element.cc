#include <ladybyte/ui/context.h>
#include <ladybyte/ui/element.h>

#include <algorithm>
#include <cmath>

#include "layout.h"

namespace ladybyte::ui {
  using namespace detail;

  bool Element::focusable() const {
    return focusable_.value_or(type_ != Type::Panel && type_ != Type::Toolbar
      && type_ != Type::Label && type_ != Type::ProgressBar && type_ != Type::Separator
      && interactive());
  }

  void Element::setFocusable(std::optional<bool> value) {
    focusable_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  void Element::setAutoFocus(bool value) {
    if (autoFocus_ == value) {
      return;
    }
    pendingAuto_ = autoFocus_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  bool Element::capturePointer() {
    if (!context_ || context_->hover_ != this || (context_->capture_ && !hasPointerCapture())) {
      return false;
    }
    context_->capture_ = this;
    invalidatePaint();
    return true;
  }

  bool Element::hasPointerCapture() const {
    return context_ && context_->capture_ == this;
  }

  void Element::releasePointer() {
    if (hasPointerCapture()) {
      context_->capture_ = nullptr;
      invalidatePaint();
    }
  }

  bool Element::requestFocus() {
    return context_ && context_->focus_.requestFocus(*this);
  }

  void Element::clearFocus() {
    if (isFocused()) {
      context_->focus_.clearFocus();
    }
  }

  bool Element::isFocused() const {
    return context_ && context_->focus_.focused() == this;
  }

  bool Element::focusVisible() const {
    return isFocused() && context_->focus_.reason() != FocusReason::Pointer;
  }

  bool Element::focusWithin() const {
    if (context_) {
      for (auto* p = context_->focus_.focused(); p; p = p->parent()) {
        if (p == this) {
          return true;
        }
      }
    }
    return false;
  }

  State Element::state() const {
    bool disabled = false;
    for (auto* p = this; p; p = p->parent_) {
      disabled |= !p->enabled_;
    }
    return {context_ && context_->hover_ == this,
      context_ && context_->capture_ == this,
      isFocused(),
      disabled,
      checked(),
      focusVisible(),
      focusWithin()};
  }

  Style Element::style() const {
    const auto interaction = state();
    auto s =
      context_ ? context_->theme_.resolve(type_, interaction) : Theme{}.resolve(type_, interaction);
    if (context_) {
      context_->cascade(*this, s);
    } else {
      css_.apply(s);
    }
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
    if (context_) {
      animate(s);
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

  void Element::checkMutation() const {
    if (context_) {
      context_->checkMutation();
    } else if (core::EventDispatcher::dispatching()) {
      throw std::logic_error("Defer removal until dispatch returns");
    }
  }

  void Element::attach(Context* c) {
    if (context_ != c) {
      transitions_.reset();
      image_.reset();
      imageRevision_ = 0;
      scoped_.clear();
      context_ = c;
      if (c && scope_) {
        setStyleScope(*scope_);
      }
    }
    if (auto* popup = controlPopup()) {
      Element* child = popup;
      child->parent_ = this;
      child->attach(c);
    }
    pendingAuto_ = autoFocus_;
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
      context_->dismissChildren(*this, DismissReason::ParentClosed);
    }
    if (context_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
  }

  void Element::setEnabled(bool value) {
    enabled_ = value;
    if (!value && context_) {
      context_->forget(this);
    }
    if (context_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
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
    if (pendingScroll_) {
      scroll_ = *pendingScroll_;
      pendingScroll_.reset();
    }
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
    if (s.backgroundImage && !bounds_.empty()) {
      auto size = s.backgroundImage->size();
      canvas.drawImage(s.backgroundImage, {0, 0, size.width, size.height}, bounds_);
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

  bool Element::scrollIntoView() {
    return scrollIntoView(0);
  }

  bool Element::scrollIntoView(float margin) {
    if (!std::isfinite(margin) || margin < 0) {
      throw std::invalid_argument("Invalid scroll margin");
    }
    bool changed = false;
    auto r = bounds();
    auto delta = [](float x, float w, float start, float size) {
      return x < start || w > size ? x - start : std::max(0.f, x + w - start - size);
    };
    if (dynamic_cast<Portal*>(this)) return false;
    for (auto* p = parent(); p; p = p->parent()) {
      if (dynamic_cast<Portal*>(p) && !p->scrolling_) break;
      if (type_ == Type::ScrollBar && p == parent()) {
        continue;
      }
      if (!p->scrolling_) {
        continue;
      }
      auto v = p->content();
      auto before = p->scrollOffset();
      float dx = std::min(margin, std::max(0.f, (v.width - r.width) / 2));
      float dy = std::min(margin, std::max(0.f, (v.height - r.height) / 2));
      changed |= p->scrollTo(before + Vec2{delta(r.x - dx, r.width + 2 * dx, v.x, v.width),
        delta(r.y - dy, r.height + 2 * dy, v.y, v.height)});
      r.x += before.x - p->scroll_.x;
      r.y += before.y - p->scroll_.y;
      if (dynamic_cast<Portal*>(p)) break;
    }
    return changed;
  }

  bool Element::deliver(const Input& e) {
    if (e.action == Action::Down) {
      events.publish(PointerDown{e});
    } else if (e.action == Action::Move) {
      events.publish(PointerMove{e});
    } else if (e.action == Action::Up) {
      events.publish(PointerUp{e});
    } else {
      events.publish(e);
    }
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
