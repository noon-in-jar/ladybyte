#pragma once
#include <ladybyte/ui/overlay.h>

namespace ladybyte::ui {
  /// Fired synchronously on a closed-to-open transition.
  struct Opened final : core::Event {};

  /// Fired after hiding a floating panel.
  struct Closed final : core::Event {
      explicit Closed(DismissReason why = DismissReason::Programmatic)
        : reason(why) {
      }

      DismissReason reason;
  };

  /// Nonmodal, dismissible portal. Logical children stay mounted while closed.
  class LB_UI_API Popup : public Portal {
      friend class Context;

    public:
      /// Start closed with placement below the anchor.
      Popup() {
        placement_ = Placement::Bottom;
        Element::setVisible(false);
        setRestoreFocus(true);
      }

      /// Show or hide, publishing a single transition event.
      void setOpen(bool value) {
        if (value) {
          open();
        } else {
          dismiss(DismissReason::Programmatic);
        }
      }

      void setVisible(bool value) override {
        setOpen(value);
      }

      /// Close with a reason, preserving the mounted subtree.
      virtual void dismiss(DismissReason);

      /// Forward an outside down after dismissal and fresh hit testing.
      void setForwardOutsidePress(bool value) {
        forward_ = value;
      }

      /// Keep painting after logical closure until finishExit().
      void setDeferExit(bool value) {
        deferExit_ = value;
        if (!value) {
          finishExit();
        }
      }

      /// Complete or cancel retained exit presentation. Reopening cancels it too.
      void finishExit() {
        if (exiting_) {
          exiting_ = false;
          invalidateLayout();
        }
      }

      bool exiting() const {
        return exiting_;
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

      void open();
      bool forward_{}, deferExit_{}, dismissing_{};
      bool outside_ = true, escape_ = true, focusOnOpen_{};
  };

  namespace detail {
    // Leaf controls draw custom rows and retain keyboard focus on the control.
    class ControlPopup final : public Popup {
      public:
        // Called during owner arrangement. The portal resolves the edge and viewport shift.
        void sizeRows(Rect anchor, float height) {
          rect_ = anchor;
          matchWidth_ = true;
          box_.limits.min.height = box_.limits.max.height = height;
        }

        std::function<bool(Vec2)> contains;
        std::function<void(graphics::Canvas&)> draw;

        void paint(graphics::Canvas& canvas) const override {
          draw(canvas);
        }

        Element* hit(Vec2 p) override {
          bool row = contains ? contains(p) : bounds().contains(p);
          return parent()->bounds().contains(p) || row ? parent() : nullptr;
        }

        void dismiss(DismissReason reason) override {
          if (!isOpen()) {
            return;
          }
          Popup::dismiss(reason);
          if (reason != DismissReason::Programmatic && reason != DismissReason::Selection) {
            parent()->onEvent(Input{Action::Cancel});
          }
        }
    };
  }  // namespace detail
}  // namespace ladybyte::ui
