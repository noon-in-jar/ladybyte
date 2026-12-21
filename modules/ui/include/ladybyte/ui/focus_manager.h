#pragma once
#include <ladybyte/ui/panel.h>

namespace ladybyte::ui {
  /// Origin of a transition, including automatic entry and restoration.
  enum class FocusReason {
    Keyboard,
    Pointer,
    Programmatic,
    Automatic,
    Restore,
    Invalidated
  };

  /// Borrowed endpoints valid during synchronous delivery. Either endpoint may be null.
  struct FocusChange : core::Event {
      FocusChange(Element* from, Element* to, FocusReason why)
        : previous(from),
          next(to),
          reason(why) {
      }

      Element* previous;   ///< Departing element.
      Element* next;       ///< Incoming element.
      FocusReason reason;  ///< Cause of this transition.

      /// Finish this dispatcher but skip subsequent ancestors for this event.
      void stopPropagation() const {
        stopped_ = true;
      }

      /// Whether ancestor delivery has been stopped.
      bool stopped() const {
        return stopped_;
      }

    private:
      mutable bool stopped_{};
  };

  /// Delivered only to the incoming element.
  struct FocusGained final : FocusChange {
      using FocusChange::FocusChange;
  };

  /// Delivered only to the departing element.
  struct FocusLost final : FocusChange {
      using FocusChange::FocusChange;
  };

  /// Bubbles from the incoming element through its ancestors.
  struct FocusIn final : FocusChange {
      using FocusChange::FocusChange;
  };

  /// Bubbles from the departing element through its ancestors.
  struct FocusOut final : FocusChange {
      using FocusChange::FocusChange;
  };

  /// A panel with a focus policy independent of its layout and contents.
  class LB_UI_API FocusScope : public Panel {
      friend class FocusManager;
      friend class Context;

    public:
      using Panel::Panel;
      /// Restrict all focus requests to this branch while active.
      void setTrap(bool);

      /// Restrict traversal once inside, allowing explicit transfers out.
      void setContain(bool value) {
        contain_ = value;
      }

      /// Cycle at a contained traversal boundary (default true).
      void setWrap(bool value) {
        wrap_ = value;
      }

      /// Return to the previous eligible element on exit.
      void setRestoreFocus(bool value) {
        restore_ = value;
      }

      /// Enable or suspend this policy without hiding the children.
      void setActive(bool);
      /// Enter at the last eligible descendant, autoFocus target or first tab stop.
      bool enter();

    private:
      bool trap_{}, contain_{}, wrap_{true}, restore_{}, active_{true}, entered_{};
      Element *last_{}, *previous_{};
  };

  /// Spatial search direction in logical screen coordinates.
  enum class FocusDirection {
    Left,
    Right,
    Up,
    Down
  };

  /// Main-thread keyboard focus for one Context. All element pointers are borrowed.
  class LB_UI_API FocusManager {
      friend class Context;
      friend class Element;
      friend class Panel;
      friend class FocusScope;
      friend class Portal;

    public:
      FocusManager(const FocusManager&) = delete;
      FocusManager& operator=(const FocusManager&) = delete;

      /// Current target or null until focus is acquired.
      Element* focused() const {
        return current_;
      }

      /// Origin of the current focus or last clearing operation.
      FocusReason reason() const {
        return reason_;
      }

      /// Check attachment, ancestor availability, focusability and the active trap.
      bool canFocus(const Element&) const;
      /// Accept an eligible transfer. Nested requests wait for current delivery.
      bool requestFocus(Element&, FocusReason = FocusReason::Programmatic);
      /// Release keyboard focus.
      void clearFocus(FocusReason = FocusReason::Programmatic);

      /// Move to the following tab stop, cycling at the context boundary.
      bool focusNext() {
        return traverse(false);
      }

      /// Move in reverse tab order.
      bool focusPrevious() {
        return traverse(true);
      }

      /// Choose the nearest tab stop in the indicated half-plane.
      bool move(FocusDirection);

      /// Enable unconsumed arrow keys for spatial navigation (off by default).
      void setDirectionalNavigation(bool value) {
        directional_ = value;
      }

    private:
      explicit FocusManager(Context& c)
        : context_(c) {
      }

      bool navigate(const Input&);
      bool traverse(bool);
      FocusScope* boundary() const;
      std::vector<Element*> candidates(Element*) const;
      Element* initial(FocusScope&) const;
      std::vector<Element*> nodes() const;
      void refresh();
      void reconcile();
      void forget(Element&);
      void run();
      void transfer(Element*, FocusReason);
      void reveal();
      Context& context_;
      Element *current_{}, *pending_{}, *removing_{};
      FocusScope* trap_{};
      FocusReason reason_{FocusReason::Programmatic}, pendingReason_{};
      bool busy_{}, requested_{}, dirty_{}, directional_{}, reveal_{};
  };
}  // namespace ladybyte::ui
