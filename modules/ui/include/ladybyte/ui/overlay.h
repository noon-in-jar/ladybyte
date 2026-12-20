#pragma once
#include <ladybyte/ui/panel.h>

namespace ladybyte::ui {
  enum class OverlayKind {
    Popup,
    Modal
  };

  /// In-window panel owned by a context. Borrow until dismissal.
  class Overlay final : public Panel {
      friend class Context;

    public:
      OverlayKind kind() const {
        return kind_;
      }

    private:
      Overlay(OverlayKind kind, Rect rect)
        : kind_(kind),
          rect_(rect) {
      }

      OverlayKind kind_;
      Rect rect_;
  };
}  // namespace ladybyte::ui
