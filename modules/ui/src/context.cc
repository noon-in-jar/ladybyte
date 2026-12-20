#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <ladybyte/ui/popup.h>
#include <ladybyte/ui/spin_box.h>
#include <ladybyte/ui/tooltip.h>

#include <algorithm>

namespace ladybyte::ui {
  void Context::checkMutation() const {
    if (dispatching_ || focus_.busy_) {
      throw std::logic_error("Defer removal until input dispatch returns");
    }
  }

  void Context::forget(Element* subtree) {
    for (auto slot : {&hover_, &capture_}) {
      for (auto* p = *slot; p; p = p->parent_) {
        if (p == subtree) {
          if (auto* bar = dynamic_cast<MenuBar*>(*slot)) {
            bar->onEvent(Input{Action::Cancel});
          }
          if (auto* combo = dynamic_cast<ComboBox*>(*slot)) {
            combo->onEvent(Input{Action::Cancel});
          }
          if (auto* spin = dynamic_cast<SpinBox*>(*slot)) {
            spin->onEvent(Input{Action::Cancel});
          }
          auto* lost = std::exchange(*slot, nullptr);
          Tooltip::update(lost, true, false, true);
          break;
        }
      }
    }
  }

  void Context::setDriver(std::unique_ptr<UpdateDriver> driver) {
    if (driver_ || root_ || updating_) {
      throw std::logic_error("UI root already managed");
    }
    driver_ = std::move(driver);
  }

  void Context::update() {
    if (updating_ || dispatching_ || focus_.busy_ || core::EventDispatcher::dispatching()) {
      return;
    }
    if (closing_) {
      closeOverlay();
    }
    if (!driver_) {
      return;
    }
    updating_ = true;
    try {
      driver_->update();
    } catch (...) {
      updating_ = false;
      throw;
    }
    updating_ = false;
    focus_.run();
  }

  void Context::setRoot(std::unique_ptr<Element> root) {
    checkMutation();
    if (driver_ && core::EventDispatcher::dispatching()) {
      throw std::logic_error("Defer managed root replacement until dispatch returns");
    }
    if (!updating_) {
      driver_.reset();
    }
    closeOverlay();
    if (root_) {
      focus_.forget(*root_);
    }
    hover_ = capture_ = nullptr;
    root_ = std::move(root);
    if (root_) {
      root_->attach(this);
      focus_.refresh();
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
    if (closing_ && !focus_.busy_ && !dispatching_) {
      closeOverlay();
    }
    if (!layoutDirty_) {
      focus_.reveal();
      if (!layoutDirty_) {
        return;
      }
    }
    if (root_ && root_->visible_ && !dynamic_cast<Portal*>(root_.get())) {
      root_->measure({size_, size_}, text_);
      root_->arrange({0, 0, size_.width, size_.height});
    }
    layoutOverlays();
    layoutDirty_ = false;
    focus_.reveal();
    if (layoutDirty_) {
      layout();
    }
  }

  void Context::paint(graphics::Canvas& canvas) {
    layout();
    if (root_ && root_->visible_ && !dynamic_cast<Portal*>(root_.get())) {
      root_->paint(canvas);
    }
    for (auto* layer : layers_) {
      if (layer->modal()) {
        canvas.drawRect({0, 0, size_.width, size_.height}, {{0, 0, 0, 90}});
      }
      layer->paint(canvas);
    }
    // Popups extend beyond the bar and its ancestors' clipping rectangles.
    if (auto* bar = dynamic_cast<MenuBar*>(focus_.focused())) {
      bar->paintPopups(canvas);
    } else if (auto* combo = dynamic_cast<ComboBox*>(focus_.focused())) {
      combo->paintPopup(canvas);
    }
    paintDirty_ = false;
  }

  void Context::change(Element*& slot, Element* target, Action leave, Action enter) {
    if (slot == target) {
      return;
    }
    auto* previous = std::exchange(slot, target);
    if (&slot == &hover_) {
      Tooltip::update(previous, true, false);
      Tooltip::update(target, true, true);
    }
    invalidatePaint();
    if (previous) {
      previous->deliver(Input{leave});
    }
    if (slot) {
      slot->deliver(Input{enter});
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
    if (dispatching_ || focus_.busy_) {
      throw std::logic_error("Recursive UI input");
    }
    if (closing_) {
      closeOverlay();
    }
    dispatching_ = true;
    bool handled;
    try {
      handled = routeInput(e);
    } catch (...) {
      dispatching_ = false;
      throw;
    }
    dispatching_ = false;
    if (closing_) {
      closeOverlay();
    }
    return handled;
  }

  bool Context::routeInput(const Input& e) {
    layout();
    auto* combo = dynamic_cast<ComboBox*>(focus_.focused());
    if (e.action == Action::Cancel || e.action == Action::Leave) {
      change(hover_, nullptr, Action::Leave, Action::Enter);
      if (e.action == Action::Cancel) {
        change(capture_, nullptr, Action::Cancel, Action::Down);
        focus_.clearFocus(FocusReason::Invalidated);
      }
      return false;
    }
    Portal* blocking = nullptr;
    for (auto* layer : layers_) {
      if (layer->modal()) blocking = layer;
    }
    bool modal = blocking != nullptr;
    if (blocking && capture_) {
      auto* owner = capture_;
      while (owner && owner != blocking) owner = owner->parent();
      if (!owner) change(capture_, nullptr, Action::Cancel, Action::Down);
    }
    if (combo && combo->isOpen() && e.action == Action::KeyDown && e.key == 27) {
      return combo->deliver(e);
    }
    if (e.action == Action::KeyDown && e.key == 27) {
      for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
        if (*it == overlay_.get()) break;
        if (auto* popup = dynamic_cast<Popup*>(*it)) {
          if (popup->escape_) {
            popup->setOpen(false);
            return true;
          }
          break;
        }
      }
    }
    if (e.action == Action::KeyDown && overlay_ && e.key == 27) {
      if (auto* spin = dynamic_cast<SpinBox*>(focus_.focused()); spin && spin->deliver(e)) {
        return true;
      }
      if (auto* bar = dynamic_cast<MenuBar*>(focus_.focused()); bar && bar->deliver(e)) {
        return true;
      }
      closeOverlay();
      return true;
    }
    if (e.action == Action::KeyDown
      && (modal ? shortcut(blocking, e) : shortcut(overlay_.get(), e) || shortcut(root_.get(), e))) {
      return true;
    }
    Element* target = focus_.focused();
    if (e.action == Action::Wheel || e.action == Action::Move || e.action == Action::Down
      || e.action == Action::Up) {
      auto* bar = dynamic_cast<MenuBar*>(focus_.focused());
      Element* hit = nullptr;
      if (bar && bar->containsPopup(e.position)) {
        hit = bar;
      } else if (combo && combo->isOpen() && combo->popup_.contains(e.position)) {
        hit = combo;
      } else {
        for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
          auto* layer = *it;
          if (layer->passThrough_ && !layer->modal()) continue;
          hit = static_cast<Element*>(layer)->hit(e.position);
          if (hit) break;
          if (auto* popup = dynamic_cast<Popup*>(layer);
            popup && popup->outside_ && e.action == Action::Down &&
            !popup->bounds().contains(e.position)) {
            popup->setOpen(false);
            return true;
          }
          if (layer == blocking) break;
          if (layer == overlay_.get()) {
            if (!modal && !layer->bounds().contains(e.position) && e.action == Action::Down) {
              closeOverlay();
              return true;
            }
            break;
          }
        }
        if (!hit && !modal && !overlay_ && root_ && !dynamic_cast<Portal*>(root_.get())) hit = root_->hit(e.position);
      }
      change(hover_, hit, Action::Leave, Action::Enter);
      if (e.action == Action::Down) {
        Tooltip::update(hover_, true, false, true);
        Tooltip::update(focus_.focused(), false, false, true);
        capture_ = hover_;
        auto* candidate = hover_;
        while (candidate && !candidate->focusable()) {
          candidate = candidate->parent_;
        }
        if (candidate) {
          focus_.requestFocus(*candidate, FocusReason::Pointer);
        } else if (!focus_.trap_) {
          focus_.clearFocus(FocusReason::Pointer);
        }
        invalidatePaint();
      }
      target = capture_ && e.action != Action::Wheel ? capture_ : hover_;
      if (e.action == Action::Up) {
        target = std::exchange(capture_, nullptr);
        if (target) {
          invalidatePaint();
        }
      }
    }
    for (auto* p = target; p; p = p->parent_) {
      if (p->deliver(e) || closing_) {
        return true;
      }
      if (p == blocking) break;
    }
    return focus_.navigate(e) || modal;
  }
}  // namespace ladybyte::ui
