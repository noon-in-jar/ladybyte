#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <array>
#include <ladybyte/ui/input.h>
#include <ladybyte/ui/imperative_contract.h>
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
    struct InlineCss;
    struct SelectorNode;
  }  // namespace detail
  class Context;
  class Portal;
  class Panel;

  /// Noncopyable tree node owned by a parent or context.
  class LB_UI_API Element : public detail::ElementModel<Element> {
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
      /// Replace inline declarations. Unsupported CSS throws std::invalid_argument.
      void setDirection(std::optional<Direction>) override;
      void setLanguage(std::optional<std::string>) override;
      void setCss(std::string_view declarations) override;
      /// Set inline declarations with an explicit virtual document URI.
      void setCssFrom(std::string_view declarations, std::string baseUri);
      /// Replace this subtree's sheets. An empty list creates an isolated boundary.
      void setStyleScope(std::vector<std::string> uris);
      /// Resume matching the nearest ancestor scope.
      void clearStyleScope();
      const auto& styleScope() const { return scope_; }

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
      void setId(std::string) override;
      void setFormName(std::string) override;
      void setDataAttributes(DataAttributes) override;
      void setColumnSpan(int value) override {
        detail::ElementModel<Element>::setColumnSpan(value);
        invalidateLayout();
      }
      /// Replace the stylesheet class list.
      void setClasses(std::vector<std::string>) override;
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

      void setText(std::string) override;
      void setRichText(core::RichText);
      const auto& richText() const { return richText_; }
      bool hasInlineLinks() const { return richText_ && richText_->hasLinks(); }

      void setFont(text::FontDescriptor);
      virtual ~Element() = default;
      Element(const Element&) = delete;
      Element& operator=(const Element&) = delete;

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

    private:
      Style style(SizeReference containingBlock) const;
      detail::SelectorNode selectorNode(bool siblings = true,bool structure = true,bool attributes = true,bool functional = true) const;

    public:
      /// Set layout limits and placement. Invalid limits throw std::invalid_argument.
      void setBox(Box) override;
      /// Override inner spacing and invalidate layout.
      void setPadding(Insets);
      /// Override fill color and invalidate painting.
      void setBackground(Color);
      /// Change layout participation. Hiding clears subtree input targets.
      void setVisible(bool) override;
      /// Change input eligibility. Disabling clears subtree input targets.
      void setEnabled(bool) override;
      /// Request measurement, arrangement and repaint.
      void invalidateLayout();
      /// Request repaint without changing layout.
      void invalidateAttributeChange();
      void invalidatePaint();
      /// Compute and cache desired size under the supplied constraints.
      Size measure(Constraints constraints, text::TextLayoutEngine&,
        SizeReference containingBlock = {}, SizeReference assigned = {});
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
      void setDisclosureOpen(bool);
      explicit Element(Type type)
        : detail::ElementModel<Element>(type) {
      }

      /// Protect borrowed control data during synchronous dispatch.
      void checkMutation() const;
      void paintFrame(graphics::Canvas&) const;
      virtual Size measureContent(Size max, text::TextLayoutEngine&);
      std::optional<core::RichText> richText_;
      text::TextLayout layout_;
      /// Inner border rectangle, including CSS padding.
      Rect paddingBox() const;
      /// Content rectangle for a proposed outer frame, before scrollbar gutters.
      Rect contentBox(Rect) const;
      virtual Rect content() const;
      virtual Element* hit(Vec2);
      virtual Element* cssHit(Vec2);

      /// Optional private presentation child of a leaf control.
      virtual Portal* controlPopup() {
        return nullptr;
      }

      virtual bool shortcut(const Input&) {
        return false;
      }
      virtual void attach(Context*);
      Context* context_{};
      Box arrangedBox_;
      Vec2 scroll_{}, limit_{};
      std::optional<Vec2> pendingScroll_;
      Size extent_{};
      SizeReference contentReference_, containingReference_;
      bool scrolling_{};
      std::optional<bool> scrollingX_, scrollingY_;
      bool scrollsHorizontally() const { return scrolling_ && scrollingX_.value_or(true); }
      bool scrollsVertically() const { return scrolling_ && scrollingY_.value_or(true); }
      Rect bounds_{};
      Size desired_{};

    private:
      std::optional<bool> focusable_;
      std::optional<int> tabIndex_;
      bool autoFocus_{}, pendingAuto_{};
      bool deliver(const Input&);
      bool handleInlineLink(const Input&);
      std::optional<std::size_t> inlineLinkAt(Vec2) const;
      std::size_t inlineNodeAt(Vec2) const;
      // Cached shaped fragments in deepest-first authored order; invalidated
      // when the rich text or its arranged text layout changes.
      mutable std::optional<std::vector<std::pair<std::size_t,Rect>>> inlineFragments_;
      // Measured presentation prefix length, not an authored text offset.
      std::size_t generatedPrefixBytes_{};
      bool moveInlineLink(bool reverse);
      void selectInlineLink(bool last);
      void setFocusedInlineLink(std::size_t index);
      State cssSelectorState() const;
      std::size_t focusedLink_{};
      std::optional<std::size_t> pressedLink_;
      bool linkKeyDown_{};
      std::unique_ptr<std::array<std::string, 6>> neighbors_;
      std::shared_ptr<const detail::InlineCss> inlineCss_;
      void applyInlineCss(Style&, SizeReference) const;
      std::vector<core::RichText::Run> styledRichRuns(const Style&) const;
      mutable std::shared_ptr<detail::Transitions> transitions_;
      void animate(Style&) const;
      mutable graphics::ImageResource image_;
      mutable std::string imageBase_, imageValue_;
      mutable size_t imageRevision_{};
      std::optional<std::vector<std::string>> scope_;
      std::vector<std::shared_ptr<detail::Sheet>> scoped_;
      std::optional<bool> scrollable_;
      std::optional<text::FontDescriptor> font_;
      std::optional<Insets> padding_;
      std::optional<Color> background_;
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
