#pragma once
#include <ladybyte/ui/imperative_contract.h>

namespace ladybyte::ui {
  class Context;
  class Panel;

  /// DOM implementation of the common imperative element contract.
  class Element : public detail::ElementModel<Element> {
      friend class Context;
      friend class Panel;
    public:
      Element() : Element(Type::Element) {}
      ~Element() override;
      void setId(std::string) override;
      void setText(std::string) override;
      void setClasses(std::vector<std::string>) override;
      void setBox(Box) override;
      void setCss(std::string_view) override;
      void setVisible(bool) override;
      void setEnabled(bool) override;

    protected:
      explicit Element(Type type) : detail::ElementModel<Element>(type) {}
      virtual void attach(Context*);
      virtual void detach() noexcept;
      virtual void configureLayout();
      void configure();
      Context* context_{};
      int handle_{};

    private:
      std::string css_;
  };

  class Panel : public Element, public detail::ChildOwner<Panel, Element> {
      friend class detail::ChildOwner<Panel, Element>;
    public:
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);
      using detail::ChildOwner<Panel, Element>::add;
      Element& add(std::unique_ptr<Element>&&);
      std::unique_ptr<Element> remove(Element&);
      void moveChild(Element&, std::size_t);

    protected:
      void attach(Context*) override;
      void detach() noexcept override;
      void configureLayout() override;

    private:
      void checkChild(const Element*) const;
      void placeChildren();
      Orientation orientation_;
      float spacing_;
      std::vector<std::unique_ptr<Element>> children_;
  };

  class Label : public Element {
    public:
      explicit Label(std::string text = {}) : Element(Type::Label) {
        setText(std::move(text));
      }
  };

  class Button final : public Label, public detail::ButtonEvents {
    public:
      explicit Button(std::string text) : Label(std::move(text)) {
        type_ = Type::Button;
      }
  };

  /// Owns the imperative root mounted in this Wasm module's DOM container.
  /// The module supports one active root, imperative or declarative, at a time.
  class Context : public detail::RootOwner<Context, Element> {
      friend class detail::RootOwner<Context, Element>;
      friend class Panel;
    public:
      Context() = default;
      ~Context();
      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;
      void setRoot(std::unique_ptr<Element>);
      /// DOM property mutations are synchronous; there is no deferred driver yet.
      void update() {}

    private:
      void checkMutation() const;
      std::unique_ptr<Element> root_;
  };
}  // namespace ladybyte::ui
