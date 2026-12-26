#include <ladybyte/ui.h>
#include "bridge.h"

#include <cmath>
#include <unordered_map>

namespace ladybyte::ui {
  namespace {
    using web_detail::apply;
    Context* activeContext{};
    std::unordered_map<int, Element*> liveWidgets;

    std::string classString(const std::vector<std::string>& values) {
      std::string result;
      for (const auto& value : values) {
        if (!result.empty()) result += ' ';
        result += value;
      }
      return result;
    }

    void resetRoot() noexcept {
      try { apply(0, "reset"); } catch (...) {}
    }
  }

  Element::~Element() { detach(); }

  void Element::setId(std::string value) {
    if (handle_) apply(handle_, "id", value);
    id_ = std::move(value);
  }

  void Element::setText(std::string value) {
    if (handle_) apply(handle_, "text", value);
    text_ = std::move(value);
  }

  void Element::setClasses(std::vector<std::string> value) {
    if (handle_) apply(handle_, "classes", classString(value));
    classes_ = std::move(value);
  }

  void Element::setBox(Box value) {
    validateBox(value);
    box_ = value;
    if (handle_) configure();
  }

  void Element::setCss(std::string_view value) {
    // Validate before storing, including detached widgets.
    apply(0, "validateCss", std::string(value));
    css_ = value;
    if (handle_) configure();
  }

  void Element::setVisible(bool value) {
    if (handle_) apply(handle_, "visible", {}, value);
    visible_ = value;
  }

  void Element::setEnabled(bool value) {
    if (handle_) apply(handle_, "enabled", {}, value);
    enabled_ = value;
  }

  void Element::configure() {
    apply(handle_, "css", css_);
    apply(handle_, "expand", {}, box_.expand);
    apply(handle_, "align", {}, int(box_.align));
    apply(handle_, "minWidth", {}, box_.limits.min.width);
    apply(handle_, "minHeight", {}, box_.limits.min.height);
    apply(handle_, "maxWidth", {}, box_.limits.max.width);
    apply(handle_, "maxHeight", {}, box_.limits.max.height);
    apply(handle_, "marginTop", {}, box_.margin.top);
    apply(handle_, "marginRight", {}, box_.margin.right);
    apply(handle_, "marginBottom", {}, box_.margin.bottom);
    apply(handle_, "marginLeft", {}, box_.margin.left);
    configureLayout();
  }

  void Element::configureLayout() {}

  void Element::attach(Context* context) {
    if (context_ || !context) throw std::invalid_argument("Expected detached widget");
    const int id = web_detail::createWidget(type_);
    handle_ = id;
    context_ = context;
    try {
      liveWidgets.emplace(id, this);
      apply(id, "id", id_);
      apply(id, "text", text_);
      apply(id, "classes", classString(classes_));
      apply(id, "visible", {}, visible_);
      apply(id, "enabled", {}, enabled_);
      configure();
    } catch (...) {
      // Only remove this node; a Panel may also have detached children.
      Element::detach();
      throw;
    }
  }

  void Element::detach() noexcept {
    if (handle_) {
      liveWidgets.erase(handle_);
      web_detail::removeWidget(handle_);
      handle_ = 0;
    }
    context_ = nullptr;
  }

  Panel::Panel(Orientation orientation, float spacing)
    : Element(Type::Panel), orientation_(orientation), spacing_(spacing) {
    if (!std::isfinite(spacing) || spacing < 0)
      throw std::invalid_argument("Invalid panel spacing");
  }

  void Panel::configureLayout() {
    apply(handle_, "orientation", {}, int(orientation_));
    apply(handle_, "spacing", {}, spacing_);
  }

  void Panel::checkChild(const Element* child) const {
    if (!child || child->parent_ || child->context_)
      throw std::invalid_argument("Expected detached child");
    for (const Element* p = this; p; p = p->parent_)
      if (p == child) throw std::invalid_argument("Tree cycle");
  }

  Element& Panel::add(std::unique_ptr<Element>&& child) {
    checkChild(child.get());
    children_.push_back(std::move(child));
    auto& added = *children_.back();
    added.parent_ = this;
    if (context_) {
      try {
        added.attach(context_);
        apply(added.handle_, "place", std::to_string(handle_), children_.size() - 1);
      } catch (...) {
        added.detach();
        added.parent_ = nullptr;
        children_.pop_back();
        throw;
      }
    }
    return added;
  }

  std::unique_ptr<Element> Panel::remove(Element& child) {
    auto it = std::ranges::find(children_, &child, &std::unique_ptr<Element>::get);
    if (it == children_.end()) return {};
    if (context_) context_->checkMutation();
    child.detach();
    child.parent_ = nullptr;
    auto result = std::move(*it);
    children_.erase(it);
    return result;
  }

  void Panel::moveChild(Element& child, std::size_t index) {
    if (context_) context_->checkMutation();
    if (!reorder(child, index)) return;
    if (context_) placeChildren();
  }

  void Panel::placeChildren() {
    for (std::size_t i = 0; i < children_.size(); ++i)
      apply(children_[i]->handle_, "place", std::to_string(handle_), i);
  }

  void Panel::attach(Context* context) {
    Element::attach(context);
    try {
      for (auto& child : children_) child->attach(context);
      placeChildren();
    } catch (...) {
      detach();
      throw;
    }
  }

  void Panel::detach() noexcept {
    for (auto& child : children_) child->detach();
    Element::detach();
  }

  Context::~Context() {
    root_.reset();
    if (activeContext == this) {
      activeContext = nullptr;
      resetRoot();
    }
  }

  void Context::checkMutation() const {
    if (core::EventDispatcher::dispatching())
      throw std::logic_error("Defer removal until input dispatch returns");
  }

  void Context::setRoot(std::unique_ptr<Element> root) {
    checkMutation();
    if (root && (root->parent_ || root->context_))
      throw std::invalid_argument("Expected detached root");
    if (root && ((activeContext && activeContext != this) || web_detail::hasDeclarativeRoot()))
      throw std::logic_error("The Web module already has a UI root");
    if (!root) {
      root_.reset();
      if (activeContext == this) {
        activeContext = nullptr;
        apply(0, "reset");
      }
      return;
    }
    const bool starting = !root_;
    try {
      if (starting) {
        apply(0, "reset");
        apply(0, "start");
      }
      root->attach(this);
      apply(root->handle_, "place", "0", 0);
    } catch (...) {
      root->detach();
      if (starting) resetRoot();
      throw;
    }
    root_ = std::move(root);
    activeContext = this;
  }

  namespace web_detail {
    bool hasImperativeRoot() { return activeContext != nullptr; }
    void clearImperativeRoot() {
      if (activeContext) activeContext->setRoot({});
    }
    bool dispatchImperative(int id, int event) {
      auto it = liveWidgets.find(id);
      if (it == liveWidgets.end()) return false;
      if (event == 0) {
        if (auto* button = dynamic_cast<Button*>(it->second)) button->clicked.publish(Clicked{});
      }
      return true;
    }
  }
}
