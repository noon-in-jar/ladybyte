#pragma once
#include <ladybyte/ui/detail/portable_widgets.h>
#include <ladybyte/ui/layout.h>
#include <ladybyte/ui/overlay_contract.h>

namespace ladybyte::graphics { class Canvas; }
namespace ladybyte::ui {
  namespace portable_detail { void refreshOverlayAnchors(); }
  class Portal : public Panel {
    friend void portable_detail::refreshOverlayAnchors();
  public:
    using Anchor = std::function<Element*()>;
    using Presentation = std::function<void(const Portal&, graphics::Canvas&)>;
    Portal() { type_ = Type::Portal; }
    void setDestination(std::string value);
    void setPriority(int value);
    void bringToFront();
    void setInteractive(bool value);
    void setAlignment(PlacementAlignment value);
    void setOffset(Vec2 value);
    void setViewportPadding(float value);
    void setFallbacks(std::vector<Placement> value);
    void setFlip(bool value);
    void setShift(bool value);
    void setMatchWidth(bool value);
    void setMatchHeight(bool value);
    void setFitAvailable(bool value);
    void setPlacement(Placement value);
    void setAnchorRect(Rect value);
    void setAnchor(Anchor value);
    void setPassThrough(bool value);
    void setRestoreFocus(bool value);
    void setVisible(bool value) override;
    virtual bool modal() const { return false; }
    void setPresentation(Presentation value) {
      if (value) throw std::invalid_argument("Custom Canvas presentation requires SDL");
    }
  protected:
    void configureLayout() override;
    void project();
    Placement placement_ = Placement::Absolute;
    PlacementAlignment alignment_ = PlacementAlignment::Start;
    Vec2 offset_{};
    Rect rect_{};
    float padding_{};
    bool flip_{true}, shift_{true}, matchWidth_{}, matchHeight_{}, fit_{};
    bool passThrough_{}, interactive_{true}, restoreFocus_{};
    std::vector<Placement> fallbacks_;
    Anchor anchor_;
    int priority_{};
    int anchorHandle_{};
  };

  class Popup : public Portal {
  public:
    Popup() {
      type_ = Type::Popup;
      placement_ = Placement::Bottom;
      visible_ = false;
      restoreFocus_ = true;
    }
    void setOpen(bool value);
    void setVisible(bool value) override { setOpen(value); }
    virtual void dismiss(DismissReason);
    bool isOpen() const { return visible_; }
    void setDismissOnOutsideClick(bool value) { outside_ = value; project(); }
    void setDismissOnEscape(bool value) { escape_ = value; project(); }
    void setForwardOutsidePress(bool value) { forward_ = value; project(); }
    void setFocusOnOpen(bool value) { focusOnOpen_ = value; project(); }
    void setDeferExit(bool value) {
      if (value) throw std::invalid_argument("Retained Canvas exit presentation requires SDL");
    }
    void finishExit() {}
    bool exiting() const { return false; }
    bool dismissOnOutsideClick() const { return outside_; }
    bool dismissOnEscape() const { return escape_; }
    bool forwardsOutsidePress() const { return forward_; }
    bool focusesOnOpen() const { return focusOnOpen_; }
  protected:
    virtual void opening() {}
    bool outside_{true}, escape_{true}, forward_{}, focusOnOpen_{};
    bool dismissing_{};
  };
  using Popover = Popup;

  class Dialog final : public Popup {
  public:
    Dialog() {
      type_ = Type::Dialog;
      placement_ = Placement::Center;
      outside_ = false;
      focusOnOpen_ = true;
    }
    void setModal(bool value) { modal_ = value; project(); }
    bool modal() const override { return modal_; }
    void finish(int code) { if (isOpen()) { result_=code; dismiss(DismissReason::Selection); } }
    std::optional<int> result() const { return result_; }
  protected:
    void opening() override { result_.reset(); }
  private:
    bool modal_{};
    std::optional<int> result_;
  };
}
