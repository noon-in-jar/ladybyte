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

  /// Logical child whose presentation parent is the context overlay layer.
  class LB_UI_API Portal : public FocusScope {
      friend class Context;
      friend class FocusManager;

    public:
      /// Select a context-local destination without reparenting.
      void setDestination(std::string);
      /// Larger priorities paint later within a destination.
      void setPriority(int);
      /// Raise above ordinary peers until another raise or priority change.
      void bringToFront();
      /// Disable pointer, keyboard and focus participation.
      void setInteractive(bool);

      /// Align across the selected edge.
      void setAlignment(PlacementAlignment value) {
        alignment_ = value;
        invalidateLayout();
      }

      /// Logical (cross, outward) distances for edges, (x,y) otherwise.
      void setOffset(Vec2 value) {
        offset_ = value;
        invalidateLayout();
      }

      /// Uniform logical inset on all viewport edges.
      void setViewportPadding(float value);

      /// Ordered alternatives. Empty uses the opposite edge.
      void setFallbacks(std::vector<Placement> value) {
        fallbacks_ = std::move(value);
        invalidateLayout();
      }

      /// Enable automatic fallback selection.
      void setFlip(bool value) {
        flip_ = value;
        invalidateLayout();
      }

      /// Clamp the final origin inside the padded viewport.
      void setShift(bool value) {
        shift_ = value;
        invalidateLayout();
      }

      /// Constrain width to the anchor width within the viewport.
      void setMatchWidth(bool value) {
        matchWidth_ = value;
        invalidateLayout();
      }

      /// Constrain height to the anchor height within the viewport.
      void setMatchHeight(bool value) {
        matchHeight_ = value;
        invalidateLayout();
      }

      /// Limit the main dimension to space on the chosen side.
      void setFitAvailable(bool value) {
        fit_ = value;
        invalidateLayout();
      }

      /// Optional paint hook for transitions. Call layer.paint(canvas) to draw the content.
      using Presentation = std::function<void(const Portal&, graphics::Canvas&)>;

      void setPresentation(Presentation value) {
        presentation_ = std::move(value);
        invalidatePaint();
      }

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
      void place(Rect, Size, text::TextLayoutEngine&, bool fixed);
      bool acceptsInput() const;
      bool acceptsPointer() const;
      Presentation presentation_;
      bool exiting_{};
      std::string destination_;
      int priority_{};
      size_t front_{};
      bool interactive_{true}, anchorMissing_{};
      PlacementAlignment alignment_{};
      Vec2 offset_{};
      float padding_{};
      std::vector<Placement> fallbacks_;
      bool flip_{true}, shift_{true}, matchWidth_{}, matchHeight_{}, fit_{};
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
