#include <ladybyte/ui/context.h>
#include <ladybyte/ui/tooltip.h>

namespace ladybyte::ui {
  void Tooltip::attach(Context* context) {
    Panel::attach(context);
    if (!context) {
      cancel();
    }
  }

  void Tooltip::show(bool value) {
    for (auto& child : children_) {
      if (auto* content = dynamic_cast<TooltipContent*>(child.get());
        content && content->showing() != value) {
        content->setVisible(value);
      }
    }
  }

  void Tooltip::cancel() {
    pending_.reset();
    hovered_ = focused_ = false;
    show(false);
  }

  void Tooltip::transition(bool value) {
    pending_.reset();
    auto delay = value ? showDelay_ : hideDelay_;
    if (delay.count() <= 0) {
      show(value);
      return;
    }
    if (!context_ || !context_->schedule) {
      if (!value) {
        show(false);
      }
      return;
    }
    pending_ = std::make_shared<int>();
    context_->schedule(delay, [this, token = std::weak_ptr(pending_), value] {
      if (token.expired()) {
        return;
      }
      pending_.reset();
      show(value);
    });
  }

  void Tooltip::update(Element* node, bool hover, bool entered, bool dismiss) {
    for (auto* p = node; p; p = p->parent()) {
      if (auto* owner = dynamic_cast<Tooltip*>(p)) {
        if (dismiss) {
          owner->cancel();
        } else {
          bool before = owner->hovered_ || owner->focused_;
          (hover ? owner->hovered_ : owner->focused_) = entered;
          bool after = owner->hovered_ || owner->focused_;
          if (before != after) {
            owner->transition(after);
          }
        }
      }
    }
  }
}  // namespace ladybyte::ui
