#pragma once
#include <array>
#include <ladybyte/ui/input.h>
#include <ladybyte/ui/style.h>

#include <memory>
#include <optional>
#include <map>

namespace ladybyte::css {
  struct Node;
}  // namespace ladybyte::css

namespace ladybyte::ui {
  namespace detail {
    struct Sheet;
  }  // namespace detail
  class Context;
  class Portal;
  class Panel;

  /// Noncopyable tree node owned by a parent or context.
  class LB_UI_API Element {
      friend class Context;
      friend class FocusManager;
      friend class FocusScope;
      friend class Panel;
      friend class Portal;
      friend class ScrollBar;

    public:
      Element()
        : Element(Type::Element) {
      }

      /// Override the widget default or pass nullopt to restore it.
      void setFocusable(std::optional<bool>);
      /// Whether the node accepts focus independently of its ancestors.
      bool focusable() const;

      /// Set traversal priority. Negative excludes sequential and spatial navigation.
      void setTabIndex(std::optional<int> value) {
        tabIndex_ = value;
      }

      /// Positive priorities precede zero in ascending order.
      int tabIndex() const {
        return tabIndex_.value_or(type_ == Type::Element && !focusable_ ? -1 : 0);
      }

      /// Request initial focus on attachment or when switched on.
      void setAutoFocus(bool);

      /// Whether this element is an initial focus target.
      bool autoFocus() const {
        return autoFocus_;
      }

      /// Request programmatic focus in the owning context.
      bool requestFocus();

      /// Claim pointer routing while hovered, unless another node owns capture.
      bool capturePointer();
      /// End this element's capture early. Pointer up also releases it.
      void releasePointer();
      /// Whether this node currently receives captured movement.
      bool hasPointerCapture() const;
      /// Release focus only if this element owns it.
      void clearFocus();
      /// Whether this element owns keyboard focus.
      bool isFocused() const;
      /// Whether the theme should display a focus indicator.
      bool focusVisible() const;
      /// Whether this element or a descendant has focus.
      bool focusWithin() const;
      /// Receives routed input before the widget's default behavior.
      core::EventDispatcher events;
      /// Replace inline declarations. Unsupported CSS throws std::invalid_argument.
      void setCss(std::string_view declarations);
      /// Set inline declarations with an explicit virtual document URI.
      void setCssFrom(std::string_view declarations, std::string baseUri);
      /// Replace this subtree's sheets. An empty list creates an isolated boundary.
      void setStyleScope(std::vector<std::string> uris);
      /// Resume matching the nearest ancestor scope.
      void clearStyleScope();
      const auto& styleScope() const { return scope_; }

      /// Stable declarative identifier within a navigation region.
      const std::string& id() const {
        return id_;
      }

      /// Set a neighbor by ID. Empty targets restore automatic traversal.
      template <FocusDirection Direction>
        requires(Direction >= FocusDirection::Left && Direction <= FocusDirection::Previous)
      void setFocusNeighbor(std::string target) {
        if (!neighbors_ && target.empty()) {
          return;
        }
        if (!neighbors_) {
          neighbors_ = std::make_unique<std::array<std::string, 6>>();
        }
        neighbors_->at(static_cast<size_t>(Direction)) = std::move(target);
      }

      /// Replace the stylesheet identifier.
      void setId(std::string);
      /// Replace the stylesheet class list.
      void setClasses(std::vector<std::string>);
      void setScrollable(bool);
      /// Scroll within the last arranged content. Returns true if the offset changed.
      bool scrollTo(Vec2);
      /// Reveal this element inside all scrolling ancestors after layout.
      bool scrollIntoView();
      /// Request a nonnegative logical margin around this element in each viewport.
      bool scrollIntoView(float margin);

      Vec2 scrollOffset() const {
        return scroll_;
      }

      Vec2 scrollLimit() const {
        return limit_;
      }

      void setText(std::string);

      const std::string& text() const {
        return text_;
      }

      void setFont(text::FontDescriptor);
      /// Main-thread lifetime guard for deferred work. Do not retain a strong reference.
      std::weak_ptr<void> lifetime() {
        if (!lifetime_) {
          lifetime_ = std::make_shared<int>();
        }
        return lifetime_;
      }

      virtual ~Element() = default;
      Element(const Element&) = delete;
      Element& operator=(const Element&) = delete;

      /// Borrow the parent or null for a detached node or root.
      Element* parent() const {
        return parent_;
      }

      /// Return the last arranged rectangle.
      Rect bounds() const {
        return bounds_;
      }

      /// Return the last measured size.
      Size desired() const {
        return desired_;
      }

      /// Read current interaction flags.
      State state() const;

      /// Checked state supplied by binary controls.
      virtual bool checked() const {
        return false;
      }

      /// Resolve the theme with local overrides.
      Style style() const;
      /// Set layout limits and placement. Invalid limits throw std::invalid_argument.
      void setBox(Box);
      /// Override inner spacing and invalidate layout.
      void setPadding(Insets);
      /// Override fill color and invalidate painting.
      void setBackground(Color);
      /// Change layout participation. Hiding clears subtree input targets.
      virtual void setVisible(bool);
      /// Change input eligibility. Disabling clears subtree input targets.
      void setEnabled(bool);
      /// Request measurement, arrangement and repaint.
      void invalidateLayout();
      /// Request repaint without changing layout.
      void invalidatePaint();
      /// Compute and cache desired size under the supplied constraints.
      Size measure(Constraints constraints, text::TextLayoutEngine&);
      /// Assign final bounds in logical coordinates.
      virtual void arrange(Rect bounds);
      /// Record drawing into a borrowed canvas.
      virtual void paint(graphics::Canvas&) const;

      /// Return true to stop bubbling.
      virtual bool onEvent(const Input&) {
        return false;
      }

      /// Return whether the element accepts hit testing.
      virtual bool interactive() const {
        return true;
      }

    protected:
      explicit Element(Type type)
        : type_(type) {
      }

      /// Protect borrowed control data during synchronous dispatch.
      void checkMutation() const;
      void paintFrame(graphics::Canvas&) const;
      virtual Size measureContent(Size max, text::TextLayoutEngine&);
      text::TextLayout layout_;
      virtual Rect content() const;
      virtual Element* hit(Vec2);

      /// Optional private presentation child of a leaf control.
      virtual Portal* controlPopup() {
        return nullptr;
      }

      virtual bool shortcut(const Input&) {
        return false;
      }
      virtual void attach(Context*);
      Type type_;
      Context* context_{};
      Element* parent_{};
      Box box_, arrangedBox_;
      Vec2 scroll_{}, limit_{};
      std::optional<Vec2> pendingScroll_;
      Size extent_{};
      bool scrolling_{};
      Rect bounds_{};
      Size desired_{};
      bool visible_ = true, enabled_ = true;

    private:
      std::shared_ptr<void> lifetime_;
      std::optional<bool> focusable_;
      std::optional<int> tabIndex_;
      bool autoFocus_{}, pendingAuto_{};
      bool deliver(const Input&);
      std::unique_ptr<std::array<std::string, 6>> neighbors_;
      std::string id_;
      std::vector<std::string> classes_;
      detail::CssStyle css_;
      mutable std::shared_ptr<detail::Transitions> transitions_;
      void animate(Style&) const;
      std::map<std::string,std::string> variables_;
      std::shared_ptr<css::Node> inlineImage_;
      mutable graphics::ImageResource image_;
      mutable std::string imageBase_, imageValue_;
      mutable size_t imageRevision_{};
      std::optional<std::vector<std::string>> scope_;
      std::vector<std::shared_ptr<detail::Sheet>> scoped_;
      std::optional<bool> scrollable_;
      std::string text_;
      std::optional<text::FontDescriptor> font_;
      std::optional<Insets> padding_;
      std::optional<Color> background_;
  };
}  // namespace ladybyte::ui
