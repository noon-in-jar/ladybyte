#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <ladybyte/ui/spin_box.h>

#include <algorithm>

namespace ladybyte::ui {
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
          if (auto* combo = dynamic_cast<ComboBox*>(*slot)) {
            combo->onEvent(Input{Action::Cancel});
          }
          if (auto* spin = dynamic_cast<SpinBox*>(*slot)) {
            spin->onEvent(Input{Action::Cancel});
          }
          *slot = nullptr;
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
    if (!driver_ || updating_ || dispatching_ || core::EventDispatcher::dispatching()) {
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
    if (overlay_) {
      layoutOverlay();
    }
    layoutDirty_ = false;
  }

  void Context::paint(graphics::Canvas& canvas) {
    layout();
    if (root_ && root_->visible_) {
      root_->paint(canvas);
    }
    if (overlay_ && overlay_->visible_) {
      if (overlay_->kind() == OverlayKind::Modal) {
        canvas.drawRect({0, 0, size_.width, size_.height}, {{0, 0, 0, 90}});
      }
      overlay_->paint(canvas);
    }
    // Popups extend beyond the bar and its ancestors' clipping rectangles.
    if (auto* bar = dynamic_cast<MenuBar*>(focus_)) {
      bar->paintPopups(canvas);
    } else if (auto* combo = dynamic_cast<ComboBox*>(focus_)) {
      combo->paintPopup(canvas);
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
    if (dispatching_) {
      throw std::logic_error("Recursive UI input");
    }
    dispatching_ = true;

    struct Reset {
        Context& ctx;

        ~Reset() {
          ctx.dispatching_ = false;
          if (ctx.closing_) {
            ctx.closeOverlay();
          }
        }
    } reset{*this};

    layout();
    auto* combo = dynamic_cast<ComboBox*>(focus_);
    if (e.action == Action::Cancel || e.action == Action::Leave) {
      change(hover_, nullptr, Action::Leave, Action::Enter);
      if (e.action == Action::Cancel) {
        change(capture_, nullptr, Action::Cancel, Action::Down);
        change(focus_, nullptr, Action::Blur, Action::Focus);
      }
      return false;
    }
    bool modal = overlay_ && overlay_->visible_ && overlay_->kind() == OverlayKind::Modal;
    if (combo && combo->isOpen() && e.action == Action::KeyDown && e.key == 27) {
      return combo->deliver(e);
    }
    if (e.action == Action::KeyDown && overlay_ && e.key == 27) {
      if (auto* spin = dynamic_cast<SpinBox*>(focus_); spin && spin->deliver(e)) {
        return true;
      }
      if (auto* bar = dynamic_cast<MenuBar*>(focus_); bar && bar->deliver(e)) {
        return true;
      }
      closeOverlay();
      return true;
    }
    if (e.action == Action::KeyDown
      && (shortcut(overlay_.get(), e) || (!modal && shortcut(root_.get(), e)))) {
      return true;
    }
    Element* target = focus_;
    if (e.action == Action::Wheel || e.action == Action::Move || e.action == Action::Down
      || e.action == Action::Up) {
      auto* bar = dynamic_cast<MenuBar*>(focus_);
      Element* hit = nullptr;
      if (bar && bar->containsPopup(e.position)) {
        hit = bar;
      } else if (combo && combo->isOpen() && combo->popup_.contains(e.position)) {
        hit = combo;
      } else if (overlay_ && overlay_->visible_) {
        hit = overlay_->hit(e.position);
        if (!modal && !overlay_->bounds().contains(e.position) && e.action == Action::Down) {
          closeOverlay();
          return true;
        }
      } else if (root_) {
        hit = root_->hit(e.position);
      }
      change(hover_, hit, Action::Leave, Action::Enter);
      if (e.action == Action::Down) {
        change(focus_, hover_, Action::Blur, Action::Focus);
        capture_ = focus_;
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
    }
    return modal;
  }
}  // namespace ladybyte::ui
