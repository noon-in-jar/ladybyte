#pragma once
#include <ladybyte/core/events/event.h>

namespace ladybyte::ui {
  enum class OverlayKind {
    Popup,
    Modal
  };

  /// Preferred edge of an anchor in logical context coordinates.
  enum class Placement {
    Bottom,
    Top,
    Left,
    Right,
    Center,
    Absolute
  };

  /// Cross-axis position relative to the anchor edge.
  enum class PlacementAlignment {
    Start,
    Center,
    End
  };
  /// Cause reported by Closed after a logical popup dismissal.
  enum class DismissReason {
    Programmatic,
    OutsidePress,
    Escape,
    Selection,
    AnchorRemoved,
    ParentClosed,
    Detached
  };

  /// Destination order precedes local priority. Missing names use the default.
  struct PortalDestination {
      int order{};
      bool passThrough{};
      bool interactive{true};
  };

  /// Fired synchronously on a closed-to-open transition.
  struct Opened final : core::Event {};

  /// Fired after hiding a floating panel.
  struct Closed final : core::Event {
      explicit Closed(DismissReason why = DismissReason::Programmatic)
        : reason(why) {
      }

      DismissReason reason;
  };

}
