#pragma once
#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/ui/export.h>

#include <limits>
#include <optional>

namespace ladybyte::ui {
  using Insets = core::Insets<float>;
  using Rect = core::Rect<float>;
  using Size = core::Size<float>;
  using math::Vec2;
  using graphics::Color;
  enum class Orientation {
    Horizontal,
    Vertical
  };
  enum class Align {
    Start,
    Center,
    End,
    Stretch
  };
  constexpr float unbounded = std::numeric_limits<float>::infinity();

  struct Constraints {
      Size min{}, max{unbounded, unbounded};
  };

  struct Box {
      Constraints limits;
      Insets margin{};
      bool expand{};
      Align align = Align::Stretch;
  };
  enum class Type {
    Panel,
    Toolbar,
    Label,
    Button
  };

  struct State {
      bool hovered{}, pressed{}, focused{}, disabled{}, checked{};
  };

  struct Style {
      Color background{0, 0, 0, 0}, foreground{32, 39, 52}, border{175, 182, 196};
      float borderWidth{}, radius{};
      Insets padding{};
      text::FontDescriptor font;
  };

  struct LB_UI_API Theme {
      Style panel{{250, 251, 253}};
      Style toolbar{{230, 233, 239}, {32, 39, 52}, {175, 182, 196}, 0, 0, {8, 6, 8, 6}};
      Style label{};
      Style button{{255, 255, 255}, {32, 39, 52}, {175, 182, 196}, 1, 5, {12, 6, 12, 6}};
      Color hover{223, 234, 255}, pressed{178, 204, 249}, focus{46, 97, 192},
        disabled{137, 143, 154};
      Style resolve(Type, State) const;
  };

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

  struct Input : core::Event {
      explicit Input(Action action, Vec2 position = {}, std::uint32_t key = 0, bool repeat = false)
        : action(action),
          position(position),
          key(key),
          repeat(repeat) {
      }

      Action action;
      Vec2 position;
      std::uint32_t key;
      bool repeat;
  };

  struct Clicked final : core::Event {};
  class Context;
  class Panel;

  class LB_UI_API Element {
      friend class Context;
      friend class Panel;

    public:
      virtual ~Element() = default;
      Element(const Element&) = delete;
      Element& operator=(const Element&) = delete;

      Element* parent() const {
        return parent_;
      }

      Rect bounds() const {
        return bounds_;
      }

      Size desired() const {
        return desired_;
      }

      State state() const;
      Style style() const;
      void setBox(Box);
      void setPadding(Insets);
      void setBackground(Color);
      void setVisible(bool);
      void setEnabled(bool);
      void invalidateLayout();
      void invalidatePaint();
      Size measure(Constraints constraints, text::TextLayoutEngine&);
      virtual void arrange(Rect bounds);
      virtual void paint(graphics::Canvas&) const;

      virtual bool onEvent(const Input&) {
        return false;
      }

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

  class LB_UI_API Panel : public Element {
    public:
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);

      template <std::derived_from<Element> T>
      Element& add(std::unique_ptr<T>&& child) {
        checkChild(child.get());
        return add(std::unique_ptr<Element>(std::move(child)));
      }

      Element& add(std::unique_ptr<Element>&&);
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

  class Toolbar final : public Panel {
    public:
      Toolbar()
        : Panel(Orientation::Horizontal, 6) {
        type_ = Type::Toolbar;
      }
  };

  class LB_UI_API Label : public Element {
    public:
      explicit Label(std::string text)
        : Element(Type::Label),
          text_(std::move(text)) {
      }

      void setText(std::string);
      void setFont(text::FontDescriptor);
      void paint(graphics::Canvas&) const override;

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override;

    private:
      std::string text_;
      std::optional<text::FontDescriptor> font_;
      text::TextLayout layout_;
  };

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
      core::EventDispatcher clicked;
  };

  class LB_UI_API Context {
      friend class Element;
      friend class Panel;

    public:
      Context() = default;
      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;
      void setRoot(std::unique_ptr<Element>);
      void setTheme(Theme);
      void resize(Size);
      void layout();
      void paint(graphics::Canvas&);
      bool dispatchEvent(const Input&);

      bool needsLayout() const {
        return layoutDirty_;
      }

      bool needsRedraw() const {
        return paintDirty_;
      }

      void invalidatePaint() {
        paintDirty_ = true;
      }

    private:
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
