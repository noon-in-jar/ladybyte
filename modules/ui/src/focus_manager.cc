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

  bool FocusScope::enter() {
    if (!context_ || !active_) {
      return false;
    }
    auto& manager = context_->focus_;
    auto* target = manager.initial(*this);
    return target && manager.requestFocus(*target, FocusReason::Restore);
  }

  std::vector<Element*> FocusManager::nodes() const {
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
      if (!p->visible_ || !p->enabled_ || p == removing_ || (portal && !portal->acceptsInput())) {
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
        if (!p->visible_ || !p->enabled_ || p == removing_ || (portal && !portal->acceptsInput())) {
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
    auto list = nodes();
    std::erase_if(list, [&](Element* e) {
      return (root && !inside(e, root)) || e->tabIndex() < 0 || !canFocus(*e);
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
    for (auto* e : nodes()) {
      if (e->autoFocus() && inside(e, &scope) && canFocus(*e)) {
        return e;
      }
    }
    auto list = candidates(&scope);
    return list.empty() ? nullptr : list.front();
  }

  bool FocusManager::traverse(bool reverse) {
    auto* scope = boundary();
    auto list = candidates(scope);
    if (list.empty()) {
      return false;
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
    return requestFocus(**it, FocusReason::Keyboard);
  }

  bool FocusManager::move(FocusDirection direction) {
    if (!current_) {
      return focusNext();
    }
    context_.layout();
    auto center = [](Rect r) {
      return Vec2{r.x + r.width / 2, r.y + r.height / 2};
    };
    auto origin = center(current_->bounds());
    Element* best = nullptr;
    float distance = std::numeric_limits<float>::max();
    for (auto* e : candidates(boundary())) {
      auto point = center(e->bounds());
      float x = point.x - origin.x, y = point.y - origin.y;
      if ((direction == FocusDirection::Left && x >= 0)
        || (direction == FocusDirection::Right && x <= 0)
        || (direction == FocusDirection::Up && y >= 0)
        || (direction == FocusDirection::Down && y <= 0)) {
        continue;
      }
      float d = x * x + y * y;
      if (d < distance) {
        distance = d;
        best = e;
      }
    }
    return best && requestFocus(*best, FocusReason::Keyboard);
  }

  bool FocusManager::navigate(const Input& e) {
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
    current_->scrollIntoView();
  }
}  // namespace ladybyte::ui
