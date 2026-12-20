#include <ladybyte/ui.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace ladybyte::ui {
  namespace {
    float inner(float size, float edges) {
      return std::max(0.f, size - edges);
    }

    Size inset(Size size, Insets p) {
      return {inner(size.width, p.left + p.right), inner(size.height, p.top + p.bottom)};
    }

    Size outer(Size size, Insets p) {
      return {size.width + p.left + p.right, size.height + p.top + p.bottom};
    }

    Size constrain(Size s, Constraints c) {
      return {std::clamp(s.width, c.min.width, c.max.width),
        std::clamp(s.height, c.min.height, c.max.height)};
    }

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

  Style Theme::resolve(Type type, State state) const {
    auto style = type == Type::Panel ? panel
      : type == Type::Toolbar        ? toolbar
      : type == Type::Button         ? button
                                     : label;
    if (state.disabled) {
      style.foreground = disabled;
    } else if (type == Type::Button) {
      if (state.pressed) {
        style.background = pressed;
      } else if (state.hovered) {
        style.background = hover;
      }
      if (state.focused) {
        style.border = focus;
      }
    }
    return style;
  }

  State Element::state() const {
    bool disabled = false;
    for (auto* p = this; p; p = p->parent_) {
      disabled |= !p->enabled_;
    }
    return {context_ && context_->hover_ == this,
      context_ && context_->capture_ == this,
      context_ && context_->focus_ == this,
      disabled};
  }

  Style Element::style() const {
    auto s = context_ ? context_->theme_.resolve(type_, state()) : Theme{}.resolve(type_, state());
    if (padding_) {
      s.padding = *padding_;
    }
    if (background_) {
      s.background = *background_;
    }
    return s;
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
    auto p = style().padding;
    auto max = constrain(c.max, box_.limits);
    desired_ = constrain(constrain(outer(measureContent(inset(max, p), text), p), box_.limits), c);
    return desired_;
  }

  void Element::arrange(Rect r) {
    bounds_ = r;
  }

  Rect Element::content() const {
    auto p = style().padding;
    auto [x, y, w, h] = bounds_;
    auto size = inset({w, h}, p);
    return {x + p.left, y + p.top, size.width, size.height};
  }

  void Element::paint(graphics::Canvas& canvas) const {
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

  Element* Element::hit(Vec2 p) {
    return visible_ && enabled_ && interactive() && bounds_.contains(p) ? this : nullptr;
  }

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
    Size total{};
    bool first = true;
    for (auto& child : children_) {
      if (!child->visible_) {
        continue;
      }
      auto margin = child->box_.margin;
      auto size = axes(outer(child->measure({{}, inset(max, margin)}, text), margin));
      total.width += size.width + (first ? 0 : spacing_);
      total.height = std::max(total.height, size.height);
      first = false;
    }
    return axes(total);
  }

  void Panel::arrange(Rect r) {
    Element::arrange(r);
    Axes axes{orientation_};
    auto [x, y, w, h] = content();
    auto available = axes({w, h});
    float remaining = available.width;
    int expand = 0, count = 0;
    for (auto& child : children_) {
      if (!child->visible_) {
        continue;
      }
      remaining -= axes(outer(child->desired_, child->box_.margin)).width;
      if (count++) {
        remaining -= spacing_;
      }
      if (child->box_.expand) {
        ++expand;
      }
    }
    float cursor = 0;
    for (auto& child : children_) {
      if (!child->visible_) {
        continue;
      }
      auto box = child->box_;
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
      return nullptr;
    }
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
      if (auto* target = (*it)->hit(p)) {
        return target;
      }
    }
    return Element::hit(p);
  }

  void Label::setText(std::string s) {
    text_ = std::move(s);
    invalidateLayout();
  }

  void Label::setFont(text::FontDescriptor f) {
    font_ = std::move(f);
    invalidateLayout();
  }

  Size Label::measureContent(Size max, text::TextLayoutEngine& engine) {
    layout_ =
      engine.layout(text_, font_.value_or(style().font), max.width == unbounded ? -1 : max.width);
    return layout_.size;
  }

  void Label::paint(graphics::Canvas& c) const {
    Element::paint(c);
    auto r = content();
    c.save();
    c.clipRect(r);
    float dx = type_ == Type::Button ? (r.width - layout_.size.width) / 2 : 0;
    c.drawText(layout_, {r.x + dx, r.y + (r.height - layout_.size.height) / 2}, style().foreground);
    c.restore();
  }

  bool Button::onEvent(const Input& e) {
    if (e.action == Action::KeyDown || e.action == Action::KeyUp) {
      if (e.key != 13 && e.key != 32) {
        return false;
      }
      if (e.action == Action::KeyDown && !e.repeat) {
        clicked.publish(Clicked{});
      }
    } else if (e.action == Action::Up && state().hovered) {
      clicked.publish(Clicked{});
    }
    return true;
  }

  void Context::checkMutation() const {
    if (dispatching_) {
      throw std::logic_error("Defer removal until input dispatch returns");
    }
  }

  void Context::forget(Element* subtree) {
    for (auto slot : {&hover_, &focus_, &capture_}) {
      for (auto* p = *slot; p; p = p->parent_) {
        if (p == subtree) {
          if (auto* bar = dynamic_cast<MenuBar*>(*slot)) {
            bar->onEvent(Input{Action::Cancel});
          }
          *slot = nullptr;
          break;
        }
      }
    }
  }

  void Context::setRoot(std::unique_ptr<Element> root) {
    checkMutation();
    focus_ = hover_ = capture_ = nullptr;
    root_ = std::move(root);
    if (root_) {
      root_->attach(this);
    }
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setTheme(Theme theme) {
    theme_ = std::move(theme);
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::resize(Size size) {
    if (size == size_) {
      return;
    }
    size_ = size;
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::layout() {
    if (!layoutDirty_) {
      return;
    }
    if (root_ && root_->visible_) {
      root_->measure({size_, size_}, text_);
      root_->arrange({0, 0, size_.width, size_.height});
    }
    layoutDirty_ = false;
  }

  void Context::paint(graphics::Canvas& canvas) {
    layout();
    if (root_ && root_->visible_) {
      root_->paint(canvas);
      // Popups extend beyond the bar and its ancestors' clipping rectangles.
      if (auto* bar = dynamic_cast<MenuBar*>(focus_)) {
        bar->paintPopups(canvas);
      }
    }
    paintDirty_ = false;
  }

  void Context::change(Element*& slot, Element* target, Action leave, Action enter) {
    if (slot == target) {
      return;
    }
    auto* previous = std::exchange(slot, target);
    invalidatePaint();
    if (previous) {
      previous->onEvent(Input{leave});
    }
    if (slot) {
      slot->onEvent(Input{enter});
    }
  }

  bool Context::shortcut(Element* node, const Input& e) {
    if (!node || !node->visible_ || !node->enabled_) {
      return false;
    }
    if (auto* bar = dynamic_cast<MenuBar*>(node)) {
      return bar->shortcut(e);
    }
    if (auto* panel = dynamic_cast<Panel*>(node)) {
      for (auto& child : panel->children_) {
        if (shortcut(child.get(), e)) {
          return true;
        }
      }
    }
    return false;
  }

  bool Context::dispatchEvent(const Input& e) {
    if (dispatching_) {
      throw std::logic_error("Recursive UI input");
    }
    dispatching_ = true;

    struct Reset {
        bool& flag;

        ~Reset() {
          flag = false;
        }
    } reset{dispatching_};

    layout();
    if (e.action == Action::Cancel || e.action == Action::Leave) {
      change(hover_, nullptr, Action::Leave, Action::Enter);
      if (e.action == Action::Cancel) {
        change(capture_, nullptr, Action::Cancel, Action::Down);
        change(focus_, nullptr, Action::Blur, Action::Focus);
      }
      return false;
    }
    if (e.action == Action::KeyDown && shortcut(root_.get(), e)) {
      return true;
    }
    Element* target = focus_;
    if (e.action == Action::Move || e.action == Action::Down || e.action == Action::Up) {
      auto* bar = dynamic_cast<MenuBar*>(focus_);
      auto* hit = bar && bar->containsPopup(e.position) ? bar
        : root_                                         ? root_->hit(e.position)
                                                        : nullptr;
      change(hover_, hit, Action::Leave, Action::Enter);
      if (e.action == Action::Down) {
        change(focus_, hover_, Action::Blur, Action::Focus);
        capture_ = focus_;
        invalidatePaint();
      }
      target = capture_ ? capture_ : hover_;
      if (e.action == Action::Up) {
        target = std::exchange(capture_, nullptr);
        if (target) {
          invalidatePaint();
        }
      }
    }
    for (auto* p = target; p; p = p->parent_) {
      if (p->onEvent(e)) {
        return true;
      }
    }
    return false;
  }
}  // namespace ladybyte::ui
