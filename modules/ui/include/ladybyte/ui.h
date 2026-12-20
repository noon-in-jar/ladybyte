#pragma once
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/ui/export.h>

#include <limits>
#include <optional>

/// Main-thread widget ownership, logical layout and input routing.
namespace ladybyte::ui {
  using Insets = core::Insets<float>;
  using Rect = core::Rect<float>;
  using Size = core::Size<float>;
  using graphics::Color;
  using math::Vec2;
  /// Main axis of a panel.
  enum class Orientation {
    Horizontal,
    Vertical
  };
  /// Placement along the cross axis.
  enum class Align {
    Start,
    Center,
    End,
    Stretch
  };
  constexpr float unbounded = std::numeric_limits<float>::infinity();

  /// Inclusive minimum and maximum logical sizes.
  struct Constraints {
      Size min{}, max{unbounded, unbounded};
  };

  /// Parent layout options. Margins lie outside assigned bounds.
  struct Box {
      Constraints limits;
      Insets margin{};
      bool expand{};
      Align align = Align::Stretch;
  };
  /// Base style selector.
  enum class Type {
    Panel,
    Toolbar,
    Label,
    Button
  };

  /// Transient visual state for theme lookup.
  struct State {
      bool hovered{}, pressed{}, focused{}, disabled{}, checked{};
  };

  /// Resolved colors, border geometry, padding and font.
  struct Style {
      Color background{0, 0, 0, 0}, foreground{32, 39, 52}, border{175, 182, 196};
      float borderWidth{}, radius{};
      Insets padding{};
      text::FontDescriptor font;
  };

  /// Base styles and interaction colors for one tree.
  struct LB_UI_API Theme {
      Style panel{{250, 251, 253}};
      Style toolbar{{230, 233, 239}, {32, 39, 52}, {175, 182, 196}, 0, 0, {8, 6, 8, 6}};
      Style label{};
      Style button{{255, 255, 255}, {32, 39, 52}, {175, 182, 196}, 1, 5, {12, 6, 12, 6}};
      Color hover{223, 234, 255}, pressed{178, 204, 249}, focus{46, 97, 192},
        disabled{137, 143, 154};
      /// Return a copy of the base style adjusted for state.
      Style resolve(Type, State) const;
  };

  /// Pointer, focus, cancellation and keyboard notifications.
  enum class Action {
    Move,
    Down,
    Up,
    Leave,
    Enter,
    Focus,
    Blur,
    Cancel,
    KeyDown,
    KeyUp
  };

  struct Modifiers {
      bool ctrl{}, shift{}, alt{}, meta{};
      bool operator==(const Modifiers&) const = default;
  };

  /// Logical pointer position or layout key and repeat flag.
  struct Input : core::Event {
      explicit Input(Action action,
        Vec2 position = {},
        std::uint32_t key = 0,
        bool repeat = false,
        Modifiers modifiers = {})
        : action(action),
          position(position),
          key(key),
          repeat(repeat),
          modifiers(modifiers) {
      }

      Action action;
      Vec2 position;
      std::uint32_t key;
      bool repeat;
      Modifiers modifiers;
  };

  /// Synchronous button activation.
  struct Clicked final : core::Event {};
  class Context;
  class Panel;

  /// Noncopyable tree node owned by a parent or context.
  class LB_UI_API Element {
      friend class Context;
      friend class Panel;

    public:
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
      /// Resolve the theme with local overrides.
      Style style() const;
      /// Set layout limits and placement. Invalid limits throw std::invalid_argument.
      void setBox(Box);
      /// Override inner spacing and invalidate layout.
      void setPadding(Insets);
      /// Override fill color and invalidate painting.
      void setBackground(Color);
      /// Change layout participation. Hiding clears subtree input targets.
      void setVisible(bool);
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
        return false;
      }

    protected:
      explicit Element(Type type)
        : type_(type) {
      }

      virtual Size measureContent(Size max, text::TextLayoutEngine&) = 0;
      Rect content() const;
      virtual Element* hit(Vec2);
      virtual void attach(Context*);
      Type type_;
      Context* context_{};
      Element* parent_{};
      Box box_;
      Rect bounds_{};
      Size desired_{};
      bool visible_ = true, enabled_ = true;

    private:
      std::optional<Insets> padding_;
      std::optional<Color> background_;
  };

  /// Owns and arranges children along one axis.
  class LB_UI_API Panel : public Element {
      friend class Context;

    public:
      /// Choose stacking direction and spacing between visible children.
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);

      /// Transfer a non-null detached child and borrow the inserted element.
      template <std::derived_from<Element> T>
      Element& add(std::unique_ptr<T>&& child) {
        checkChild(child.get());
        return add(std::unique_ptr<Element>(std::move(child)));
      }

      /// Transfer a non-null detached child and borrow the inserted element.
      Element& add(std::unique_ptr<Element>&&);
      /// Transfer a direct child out of the panel or return null. Defer until dispatch ends.
      std::unique_ptr<Element> remove(Element&);
      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;
      Element* hit(Vec2) override;
      void attach(Context*) override;

    private:
      void checkChild(const Element*) const;
      Orientation orientation_;
      float spacing_;
      std::vector<std::unique_ptr<Element>> children_;
  };

  /// Horizontal panel with toolbar styling and six logical units of spacing.
  class Toolbar final : public Panel {
    public:
      Toolbar()
        : Panel(Orientation::Horizontal, 6) {
        type_ = Type::Toolbar;
      }
  };

  /// Clipped text backed by a measured glyph layout.
  class LB_UI_API Label : public Element {
    public:
      explicit Label(std::string text)
        : Element(Type::Label),
          text_(std::move(text)) {
      }

      /// Replace owned UTF-8 content and invalidate layout.
      void setText(std::string);
      /// Override the text font and invalidate layout.
      void setFont(text::FontDescriptor);
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      std::string text_;
      std::optional<text::FontDescriptor> font_;
      text::TextLayout layout_;
  };

  /// Interactive label activated by pointer release, Space or Enter.
  class LB_UI_API Button final : public Label {
    public:
      explicit Button(std::string text)
        : Label(std::move(text)) {
        type_ = Type::Button;
      }

      bool interactive() const override {
        return true;
      }

      bool onEvent(const Input&) override;
      /// Publishes Clicked synchronously. Keep the connection alive.
      core::EventDispatcher clicked;
  };

  /// Owns the root and layout engine. Input targets are borrowed.
  class LB_UI_API Context {
      friend class Element;
      friend class Panel;

    public:
      Context() = default;
      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;
      /// Replace or clear the owned root outside dispatch.
      void setRoot(std::unique_ptr<Element>);
      /// Replace tree styles and invalidate layout.
      void setTheme(Theme);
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
      bool shortcut(Element*, const Input&);
      void forget(Element*);
      void change(Element*&, Element*, Action, Action);
      void checkMutation() const;
      Theme theme_;
      text::TextLayoutEngine text_;
      Size size_{};
      bool layoutDirty_ = true, paintDirty_ = true, dispatching_{};
      Element *hover_{}, *focus_{}, *capture_{};
      std::unique_ptr<Element> root_;
  };
}  // namespace ladybyte::ui
