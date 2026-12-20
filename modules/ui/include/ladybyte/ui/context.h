#pragma once
#include <ladybyte/ui/overlay.h>

#include <map>
#include <stdexcept>

namespace ladybyte::ui {
  /// Optional main-thread source of retained tree updates.
  struct UpdateDriver {
      virtual ~UpdateDriver() = default;

    private:
      friend class Context;
      /// Apply pending changes outside synchronous event delivery.
      virtual void update() = 0;
  };

  /// Owns the root and layout engine. Input targets are borrowed.
  class LB_UI_API Context {
      friend class Element;
      friend class Panel;

    public:
      Context() = default;
      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      /// Construct the owned root and borrow it until replacement or destruction.
      /// @throws std::logic_error if a root exists or input dispatch is active.
      template <std::derived_from<Element> T, typename... Args>
      T& createElement(Args&&... args) {
        checkMutation();
        if (root_) {
          throw std::logic_error("UI root already exists");
        }
        auto root = std::make_unique<T>(std::forward<Args>(args)...);
        auto& result = *root;
        setRoot(std::move(root));
        return result;
      }

      /// Create one in-window popup or modal panel in logical coordinates.
      Overlay& openOverlay(OverlayKind, Rect);
      /// During input dispatch destruction is deferred until delivery finishes.
      void closeOverlay();

      Overlay* overlay() const {
        return overlay_.get();
      }

      /// Replace or clear the owned root outside dispatch, releasing any
      /// driver unless called by the driver itself.
      void setRoot(std::unique_ptr<Element>);

      /// Borrow the current update source, if any.
      UpdateDriver* driver() const {
        return driver_.get();
      }

      /// Install an update source on an empty context. It exclusively manages
      /// root children until external root replacement or context destruction.
      void setDriver(std::unique_ptr<UpdateDriver>);
      /// Process pending work. Nested calls and calls during dispatch defer work.
      void update();
      /// Replace tree styles and invalidate layout.
      void setTheme(Theme);
      /// Replace type and universal CSS rules atomically. Invalid CSS throws std::invalid_argument.
      void setStyleSheet(std::string_view source);
      /// Set the logical viewport size.
      void resize(Size);
      /// Measure and arrange a dirty tree.
      void layout();
      /// Run pending layout and record the tree, clearing the paint flag.
      void paint(graphics::Canvas&);
      /// Route input synchronously. Recursive dispatch throws std::logic_error.
      /// @return True when a handler consumed the input.
      bool dispatchEvent(const Input&);

      /// True if measurement or arrangement is pending.
      bool needsLayout() const {
        return layoutDirty_;
      }

      /// True if a new frame is needed.
      bool needsRedraw() const {
        return paintDirty_;
      }

      /// Request repaint without changing layout.
      void invalidatePaint() {
        paintDirty_ = true;
      }

    private:
      friend class MenuBar;
      friend class ComboBox;
      bool shortcut(Element*, const Input&);
      void forget(Element*);
      void change(Element*&, Element*, Action, Action);
      void checkMutation() const;
      void layoutOverlay();
      std::unique_ptr<Overlay> overlay_;
      bool closing_{};
      Theme theme_;
      std::map<Type, detail::CssStyle> styles_;
      using NamedRules = std::vector<std::pair<std::string, detail::CssStyle>>;
      NamedRules classes_, ids_;
      text::TextLayoutEngine text_;
      Size size_{};
      bool layoutDirty_ = true, paintDirty_ = true, dispatching_{};
      Element *hover_{}, *focus_{}, *capture_{};
      std::unique_ptr<Element> root_;
      bool updating_{};
      std::unique_ptr<UpdateDriver> driver_;
  };
}  // namespace ladybyte::ui
