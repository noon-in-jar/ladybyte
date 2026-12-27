#include <ladybyte/ui/context.h>
#include <ladybyte/ui/tooltip.h>

#include <algorithm>
#include <limits>

#include "control_keys.h"

namespace ladybyte::ui {
  namespace {
    bool inside(const Element* node, const Element* root) {
      for (; node; node = node->parent()) {
        if (node == root) {
          return true;
        }
      }
      return false;
    }

    template <class E>
    void bubble(Element* node, const E& event) {
      for (; node && !event.stopped(); node = node->parent()) {
        node->events.publish(event);
      }
    }
  }  // namespace

  void FocusScope::setTrap(bool value) {
    trap_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  void FocusScope::setActive(bool value) {
    active_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  std::map<std::string, Vec2> FocusScope::scrollPositions() {
    std::map<std::string, Vec2> offsets;
    if (context_) {
      for (auto* e : context_->focus_.nodes(this)) {
        if (e->scrolling_ && !e->id().empty()) {
          offsets[e->id()] = e->scrollOffset();
        }
      }
    }
    return offsets;
  }

  void FocusScope::restoreScroll(const std::map<std::string, Vec2>& offsets) {
    if (!context_ || offsets.empty()) {
      return;
    }
    for (auto* e : context_->focus_.nodes(this)) {
      auto it = offsets.find(e->id());
      if (it == offsets.end()) {
        continue;
      }
      auto value = it->second;
      if (std::isfinite(value.x) && std::isfinite(value.y) && value.x >= 0 && value.y >= 0) {
        e->pendingScroll_ = value;
        e->invalidateLayout();
      }
    }
  }

  bool FocusScope::onEvent(const Input& e) {
    if (!searchEnabled_ || !active_ || !context_ || e.action != Action::KeyDown || e.modifiers.alt
      || e.modifiers.ctrl || e.modifiers.meta || e.key < 33 || e.key > 126) {
      return false;
    }
    auto fold = [](char c) {
      return c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c;
    };
    auto now = std::chrono::steady_clock::now();
    if (now - lastKey_ > searchTimeout) {
      prefix_.clear();
    }
    lastKey_ = now;
    char c = fold(static_cast<char>(e.key));
    if (prefix_.size() != 1 || prefix_.front() != c) {
      prefix_ += c;
    }
    auto& manager = context_->focus_;
    auto list = manager.candidates(this);
    auto current = std::ranges::find(list, manager.focused());
    if (current != list.end()) {
      std::rotate(list.begin(), current + 1, list.end());
    }
    for (auto* item : list) {
      auto& label = item->text();
      if (label.size() >= prefix_.size()
        && std::equal(prefix_.begin(), prefix_.end(), label.begin(), [&](char a, char b) {
             return a == fold(b);
           })) {
        return manager.requestFocus(*item, FocusReason::Keyboard);
      }
    }
    prefix_.clear();
    return false;
  }

  bool FocusScope::enter(std::string_view id) {
    if (context_ && active_ && !id.empty()) {
      auto& manager = context_->focus_;
      for (auto* element : manager.candidates(this)) {
        if (element->id() == id) {
          return manager.requestFocus(*element, FocusReason::Restore);
        }
      }
    }
    return enter();
  }

  bool FocusScope::enter() {
    if (!context_ || !active_) {
      return false;
    }
    auto& manager = context_->focus_;
    auto* target = manager.initial(*this);
    return target && manager.requestFocus(*target, FocusReason::Restore);
  }

  std::vector<Element*> FocusManager::nodes(Element* root) const {
    std::vector<Element*> result;
    auto visit = [&](auto& self, Element* node) -> void {
      if (!node) {
        return;
      }
      result.push_back(node);
      if (auto* popup = node->controlPopup()) {
        result.push_back(popup);
      }
      if (auto* panel = dynamic_cast<Panel*>(node)) {
        for (auto& child : panel->children_) {
          self(self, child.get());
        }
      }
    };
    if (root) {
      visit(visit, root);
      return result;
    }
    visit(visit, context_.root_.get());
    visit(visit, context_.overlay_.get());
    return result;
  }

  bool FocusManager::canFocus(const Element& e) const {
    if (e.context_ != &context_ || !e.focusable() || (trap_ && !inside(&e, trap_))) {
      return false;
    }
    for (auto* p = &e; p; p = p->parent()) {
      auto* portal = dynamic_cast<const Portal*>(p);
      if (!p->locallyVisible() || !p->enabled_ || p == removing_ || (portal && !portal->acceptsInput())) {
        return false;
      }
    }
    return true;
  }

  bool FocusManager::requestFocus(Element& e, FocusReason reason) {
    if (!canFocus(e)) {
      return false;
    }
    pending_ = &e;
    pendingReason_ = reason;
    requested_ = true;
    run();
    return true;
  }

  void FocusManager::clearFocus(FocusReason reason) {
    pending_ = nullptr;
    pendingReason_ = reason;
    requested_ = true;
    run();
  }

  void FocusManager::refresh() {
    dirty_ = true;
    if (!context_.updating_) {
      run();
    }
  }

  void FocusManager::forget(Element& subtree) {
    // Removal is guarded against nested mutations. Keep the old path intact for bubbling.
    removing_ = &subtree;
    try {
      dirty_ = true;
      run();
    } catch (...) {
      removing_ = nullptr;
      dirty_ = true;
      throw;
    }
    for (auto* node : nodes()) {
      if (auto* s = dynamic_cast<FocusScope*>(node)) {
        if (inside(s->last_, &subtree)) {
          s->last_ = nullptr;
        }
        if (inside(s->previous_, &subtree) || inside(s, &subtree)) {
          s->previous_ = nullptr;
        }
      }
    }
    removing_ = nullptr;
  }

  void FocusManager::reconcile() {
    dirty_ = false;
    auto all = nodes();
    auto* oldTrap = trap_;
    trap_ = nullptr;
    Portal* modal = nullptr;
    Element* automatic = nullptr;
    Element* restore = nullptr;
    for (auto* node : all) {
      auto* s = dynamic_cast<FocusScope*>(node);
      if (!s) {
        continue;
      }
      bool available = true;
      for (auto* p = node; p; p = p->parent()) {
        auto* portal = dynamic_cast<Portal*>(p);
        if (!p->locallyVisible() || !p->enabled_ || p == removing_ || (portal && !portal->acceptsInput())) {
          available = false;
          break;
        }
      }
      auto* layer = dynamic_cast<Portal*>(s);
      if (available && layer && layer->modal() && (!modal || !context_.below(*layer, *modal))) {
        modal = layer;
      }
      if (s->active_ && available) {
        if (s->trap_) {
          trap_ = s;
        }
      } else if (s->entered_) {
        if (s->restore_ && (inside(current_, s) || !current_) && !restore) {
          restore = s->previous_;
        }
        s->entered_ = false;
        s->previous_ = nullptr;
      }
    }
    if (modal && !inside(trap_, modal)) {
      trap_ = modal;
    }
    if (trap_ && trap_ != oldTrap && !trap_->entered_) {
      trap_->previous_ = current_;
      trap_->entered_ = true;
    }
    for (auto* node : all) {
      if (node->pendingAuto_ && canFocus(*node)) {
        node->pendingAuto_ = false;
        if (!automatic) {
          automatic = node;
        }
      }
    }
    // A listener can disable the outgoing branch and explicitly choose its successor.
    if (requested_ && (!pending_ || canFocus(*pending_))) {
      return;
    }
    if (restore && canFocus(*restore)) {
      requestFocus(*restore, FocusReason::Restore);
    } else if (automatic) {
      requestFocus(*automatic, FocusReason::Automatic);
    } else if (trap_ && (!current_ || !canFocus(*current_))) {
      if (auto* target = initial(*trap_)) {
        requestFocus(*target, FocusReason::Automatic);
      } else if (current_) {
        clearFocus(FocusReason::Invalidated);
      }
    } else if (current_ && !canFocus(*current_)) {
      clearFocus(FocusReason::Invalidated);
    }
  }

  void FocusManager::run() {
    if (busy_) {
      return;
    }
    busy_ = true;
    try {
      // Coalesce nested requests and bound cycles between opposing listeners.
      for (int i = 0; i < 32 && (dirty_ || requested_); ++i) {
        if (dirty_) {
          reconcile();
        }
        if (!requested_) {
          break;
        }
        requested_ = false;
        auto* target = std::exchange(pending_, nullptr);
        if (!target || canFocus(*target)) {
          transfer(target, pendingReason_);
        }
      }
      requested_ = false;
      pending_ = nullptr;
      if (current_ && !canFocus(*current_)) {
        current_ = nullptr;
      }
    } catch (...) {
      busy_ = requested_ = false;
      pending_ = nullptr;
      if (current_ && !canFocus(*current_)) {
        current_ = nullptr;
      }
      throw;
    }
    busy_ = false;
  }

  void FocusManager::transfer(Element* target, FocusReason why) {
    auto* old = std::exchange(current_, target);
    reason_ = why;
    context_.invalidatePaint();
    reveal_ = target != nullptr;
    if (context_.focusAffectsLayout(old) || context_.focusAffectsLayout(target)) {
      context_.layoutDirty_ = true;
    }
    if (old == target) {
      return;
    }
    for (auto* p = target; p; p = p->parent()) {
      if (auto* s = dynamic_cast<FocusScope*>(p); s && s->active_) {
        if (!s->entered_ || (why != FocusReason::Restore && s != trap_ && old && !inside(old, s))) {
          s->previous_ = old;
        }
        s->entered_ = true;
        s->last_ = target;
      }
    }
    Tooltip::update(old, false, false, why == FocusReason::Invalidated);
    if (why != FocusReason::Pointer) {
      Tooltip::update(target, false, true);
    }
    if (old) {
      old->deliver(Input{Action::Blur});
      old->events.publish(FocusLost{old, target, why});
      bubble(old, FocusOut{old, target, why});
    }
    if (target) {
      target->deliver(Input{Action::Focus});
      target->events.publish(FocusGained{old, target, why});
      bubble(target, FocusIn{old, target, why});
    }
  }

  FocusScope* FocusManager::boundary() const {
    for (auto* p = current_; p; p = p->parent()) {
      if (auto* s = dynamic_cast<FocusScope*>(p); s && s->active_ && (s->contain_ || s == trap_)) {
        return s;
      }
    }
    return trap_;
  }

  std::vector<Element*> FocusManager::candidates(Element* root) const {
    auto list = nodes(root);
    std::erase_if(list, [&](Element* e) {
      return e->tabIndex() < 0 || !canFocus(*e);
    });
    std::stable_sort(list.begin(), list.end(), [](Element* a, Element* b) {
      int x = a->tabIndex(), y = b->tabIndex();
      return x != 0 && (!y || x < y);
    });
    return list;
  }

  Element* FocusManager::initial(FocusScope& scope) const {
    if (scope.last_ && canFocus(*scope.last_)) {
      return scope.last_;
    }
    for (auto* e : nodes(&scope)) {
      if (e->autoFocus() && canFocus(*e)) {
        return e;
      }
    }
    auto list = candidates(&scope);
    return list.empty() ? nullptr : list.front();
  }

  bool FocusManager::focusById(std::string_view id) {
    if (id.empty()) {
      return false;
    }
    for (auto* target : candidates(boundary())) {
      if (target->id() == id) {
        return requestFocus(*target, FocusReason::Keyboard);
      }
    }
    return false;
  }

  Element* FocusManager::neighbor(FocusDirection direction,
    const std::vector<Element*>& list) const {
    if (!current_ || !current_->neighbors_) {
      return nullptr;
    }
    auto& id = current_->neighbors_->at(static_cast<size_t>(direction));
    if (id.empty()) {
      return nullptr;
    }
    auto* region = current_->parent();
    while (region && !dynamic_cast<FocusScope*>(region)) {
      region = region->parent();
    }
    for (auto* element : list) {
      if (element->id() == id && (!region || inside(element, region))) {
        return element;
      }
    }
    return stopAtMissingNeighbor ? current_ : nullptr;
  }

  bool FocusManager::traverse(bool reverse) {
    if (current_ && current_->moveInlineLink(reverse)) {
      // Internal link traversal changes the focus reason even when the
      // retained paragraph itself remains the focus owner.
      transfer(current_, FocusReason::Keyboard);
      return true;
    }
    auto* scope = boundary();
    auto list = candidates(scope);
    if (list.empty()) {
      return false;
    }
    if (auto* target = neighbor(reverse ? FocusDirection::Previous : FocusDirection::Next, list)) {
      const bool changed = target != current_ && requestFocus(*target, FocusReason::Keyboard);
      if (changed) target->selectInlineLink(reverse);
      return changed;
    }
    if (reverse) {
      std::ranges::reverse(list);
    }
    auto it = std::ranges::find(list, current_);
    if (it == list.end()) {
      it = list.begin();
    } else if (++it == list.end()) {
      if (scope && !scope->wrap_) {
        return false;
      }
      it = list.begin();
    }
    const bool changed = requestFocus(**it, FocusReason::Keyboard);
    if (changed) (*it)->selectInlineLink(reverse);
    return changed;
  }

  bool FocusManager::move(FocusDirection direction) {
    using enum FocusDirection;
    if (direction == Next || direction == Previous) {
      return traverse(direction == Previous);
    }
    if (direction == First || direction == Last) {
      auto list = candidates(boundary());
      return !list.empty()
        && requestFocus(*(direction == First ? list.front() : list.back()), FocusReason::Keyboard);
    }
    if (!current_) {
      return focusNext();
    }
    context_.layout();
    auto center = [](Rect r) {
      return Vec2{r.x + r.width / 2, r.y + r.height / 2};
    };
    auto* scope = boundary();
    auto list = candidates(scope);
    if (auto* target = neighbor(direction, list)) {
      return target != current_ && requestFocus(*target, FocusReason::Keyboard);
    }
    // A scroll viewport can reveal an off-screen child. Ordinary panels clip it.
    std::erase_if(list, [](Element* element) {
      auto r = element->bounds();
      if (r.width <= 0 || r.height <= 0) {
        return true;
      }
      for (auto* p = element->parent(); p; p = p->parent()) {
        if (p->scrolling_) {
          break;
        }
        auto clip = p->content();
        if (r.x >= clip.x + clip.width || r.x + r.width <= clip.x || r.y >= clip.y + clip.height
          || r.y + r.height <= clip.y) {
          return true;
        }
        if (dynamic_cast<Portal*>(p)) {
          break;
        }
      }
      return false;
    });
    auto bounds = current_->bounds();
    auto origin = center(bounds);
    Element* best = nullptr;
    float distance = std::numeric_limits<float>::max();
    for (auto* e : list) {
      auto point = center(e->bounds());
      float x = point.x - origin.x, y = point.y - origin.y;
      if ((direction == FocusDirection::Left && x >= 0)
        || (direction == FocusDirection::Right && x <= 0)
        || (direction == FocusDirection::Up && y >= 0)
        || (direction == FocusDirection::Down && y <= 0)) {
        continue;
      }
      auto rect = e->bounds();
      bool horizontal = direction == Left || direction == Right;
      float cross = std::abs(horizontal ? y : x);
      float span = horizontal ? bounds.height + rect.height : bounds.width + rect.width;
      float gap = std::max(0.f, cross - span / 2);
      float d = spatialCost ? spatialCost(bounds, rect, direction) : x * x + y * y + 4 * gap * gap;
      if (d < distance) {
        distance = d;
        best = e;
      }
    }
    if (!best && scope && scope->wrap_ && !list.empty()) {
      best = direction == Left || direction == Up ? list.back() : list.front();
    }
    return best && best != current_ && requestFocus(*best, FocusReason::Keyboard);
  }

  bool FocusManager::navigate(const Input& e) {
    if (e.action == Action::KeyDown && keyMapping) {
      auto direction = keyMapping(e);
      return direction && move(*direction);
    }
    if (e.action != Action::KeyDown || e.modifiers.alt || e.modifiers.ctrl || e.modifiers.meta) {
      return false;
    }
    if (e.key == 9) {
      return traverse(e.modifiers.shift) || trap_;
    }
    if (!directional_) {
      return false;
    }
    switch (e.key) {
      case detail::left:
        return move(FocusDirection::Left);
      case detail::right:
        return move(FocusDirection::Right);
      case detail::up:
        return move(FocusDirection::Up);
      case detail::down:
        return move(FocusDirection::Down);
      default:
        return false;
    }
  }

  void FocusManager::reveal() {
    if (!std::exchange(reveal_, false) || !current_) {
      return;
    }
    current_->scrollIntoView(std::isfinite(scrollMargin) ? std::max(0.f, scrollMargin) : 0.f);
  }
}  // namespace ladybyte::ui
