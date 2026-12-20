#pragma once
#include <ladybyte/ui/focus_manager.h>

#include <functional>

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

  /// Logical child whose presentation parent is the context overlay layer.
  class LB_UI_API Portal : public FocusScope {
      friend class Context;

    public:
      /// Whether presentation blocks input to lower layers.
      virtual bool modal() const {
        return false;
      }

      /// Resolve a live anchor at layout time. Return null if detached.
      using Anchor = std::function<Element*()>;

      /// Set the preferred side. Opposite edges are tried on overflow.
      void setPlacement(Placement value) {
        placement_ = value;
        invalidateLayout();
      }

      /// Set a fixed anchor or absolute position in context coordinates.
      void setAnchorRect(Rect value) {
        rect_ = value;
        invalidateLayout();
      }

      /// An element anchor takes precedence over a fixed rectangle.
      void setAnchor(Anchor value) {
        anchor_ = std::move(value);
        invalidateLayout();
      }

      /// Allow pointer events to reach lower layers.
      void setPassThrough(bool value) {
        passThrough_ = value;
      }

      /// Context coordinates relative to the presented panel.
      Vec2 globalToLocal(Vec2 point) const {
        return point - Vec2{bounds_.x, bounds_.y};
      }

      /// Map panel coordinates to the presentation layer.
      Vec2 localToGlobal(Vec2 point) const {
        return point + Vec2{bounds_.x, bounds_.y};
      }

    protected:
      Placement placement_ = Placement::Absolute;
      Rect rect_{};
      Anchor anchor_;
      bool passThrough_{};
  };

  /// In-window panel owned by a context. Borrow until dismissal.
  class Overlay final : public Portal {
      friend class Context;

    public:
      bool modal() const override {
        return kind_ == OverlayKind::Modal;
      }

      OverlayKind kind() const {
        return kind_;
      }

    private:
      Overlay(OverlayKind kind, Rect rect)
        : kind_(kind) {
        rect_ = rect;
        setTrap(kind == OverlayKind::Modal);
        setRestoreFocus(true);
      }

      OverlayKind kind_;
  };
}  // namespace ladybyte::ui
