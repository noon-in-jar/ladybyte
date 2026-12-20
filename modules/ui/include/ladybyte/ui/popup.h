#pragma once
#include <ladybyte/ui/overlay.h>

namespace ladybyte::ui {
  /// Fired synchronously on a closed-to-open transition.
  struct Opened final : core::Event {};

  /// Fired after hiding a floating panel.
  struct Closed final : core::Event {};

  /// Nonmodal, dismissible portal. Logical children stay mounted while closed.
  class LB_UI_API Popup : public Portal {
      friend class Context;

    public:
      /// Start closed with placement below the anchor.
      Popup() {
        placement_ = Placement::Bottom;
        setVisible(false);
        setRestoreFocus(true);
      }

      /// Show or hide, publishing a single transition event.
      void setOpen(bool value) {
        if (visible_ == value) {
          return;
        }
        if (value) {
          opening();
        }
        setVisible(value);
        if (value) {
          if (focusOnOpen_) {
            enter();
          }
          events.publish(Opened{});
        } else {
          events.publish(Closed{});
        }
      }

      /// Current visibility requested by the caller.
      bool isOpen() const {
        return visible_;
      }

      /// Consume the outside press and close the top popup.
      void setDismissOnOutsideClick(bool value) {
        outside_ = value;
      }

      /// Close on Escape.
      void setDismissOnEscape(bool value) {
        escape_ = value;
      }

      /// Enter this focus scope when opened, without trapping traversal.
      void setFocusOnOpen(bool value) {
        focusOnOpen_ = value;
      }

    protected:
      virtual void opening() {
      }

      bool outside_ = true, escape_ = true, focusOnOpen_{};
  };
}  // namespace ladybyte::ui
