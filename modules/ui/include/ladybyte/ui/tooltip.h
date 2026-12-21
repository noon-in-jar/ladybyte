#pragma once
#include <ladybyte/ui/overlay.h>

#include <chrono>

namespace ladybyte::ui {
  /// Noninteractive floating content for the enclosing Tooltip.
  class TooltipContent final : public Portal {
    public:
      TooltipContent() {
        setVisible(false);
        setPassThrough(true);
        setInteractive(false);
        setPlacement(Placement::Top);
        setAnchor([this] {
          return parent();
        });
      }

      /// True while the delayed presentation is active.
      bool showing() const {
        return visible_;
      }
  };

  /// Wrap an owner and a TooltipContent. Delays use Context's UI scheduler.
  class LB_UI_API Tooltip final : public Panel {
      friend class Context;
      friend class FocusManager;

    public:
      /// Delay after hover or keyboard focus. Defaults to 500 ms.
      void setDelay(std::chrono::milliseconds delay) {
        showDelay_ = delay;
      }

      /// Delay after both hover and focus leave. Defaults to immediate.
      void setHideDelay(std::chrono::milliseconds delay) {
        hideDelay_ = delay;
      }

    protected:
      void attach(Context*) override;

    private:
      void show(bool);
      void transition(bool);
      void cancel();
      static void update(Element*, bool hover, bool entered, bool cancel = false);
      std::chrono::milliseconds showDelay_{500}, hideDelay_{};
      std::shared_ptr<int> pending_;
      bool hovered_{}, focused_{};
  };
}  // namespace ladybyte::ui
