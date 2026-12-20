#pragma once
#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative/state.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <algorithm>
#include <functional>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>

/// Optional main-thread descriptions, components and retained tree updates.
namespace ladybyte::ui::declarative {
  namespace detail {
    struct Mounted;

    struct Property {
        virtual void evaluate(Branch&) {
        }

        virtual void refresh(ui::Element&, Branch&) {
        }

        virtual ~Property() = default;
        virtual std::type_index id() const = 0;
        virtual bool same(const Property&) const = 0;
        virtual void apply(ui::Element&, bool reset) const = 0;
    };

    template <auto Setter>
    struct PropertyId {};

    template <class T, auto Setter, class V>
    struct Value : Property {
        V value, fallback;

        Value(V value, V fallback)
          : value(std::move(value)),
            fallback(std::move(fallback)) {
        }

        std::type_index id() const override {
          return typeid(PropertyId<Setter>);
        }

        bool same(const Property& other) const override {
          auto* p = dynamic_cast<const Value*>(&other);
          return p && p->value == value;
        }

        void apply(ui::Element& element, bool reset) const override {
          std::invoke(Setter, static_cast<T&>(element), reset ? fallback : value);
        }
    };

    template <class T, auto Setter, class V>
    struct Binding final : Value<T, Setter, V> {
        std::function<V()> read;
        std::shared_ptr<Dependency> dependency;

        Binding(std::function<V()> read, V fallback)
          : Value<T, Setter, V>(fallback, fallback),
            read(std::move(read)) {
        }

        void evaluate(Branch& pending) override {
          Evaluation evaluation(dependency, pending);
          this->value = read();
        }

        void refresh(ui::Element& element, Branch& pending) override {
          if (!dependency->dirty) {
            return;
          }
          auto old = std::move(this->value);
          evaluate(pending);
          if (old != this->value) {
            this->apply(element, false);
          }
        }
    };

    using Connect = std::function<core::EventConnection(ui::Element&)>;
  }  // namespace detail

  /// Copyable, non-owning slot attached to one mounted element at a time.
  template <std::derived_from<ui::Element> T>
  class ElementRef {
      template <std::derived_from<ui::Element>>
      friend class Builder;
      std::shared_ptr<ui::Element*> slot_ = std::make_shared<ui::Element*>(nullptr);

    public:
      /// Borrow until detachment, unmount or context destruction.
      T* get() const {
        return static_cast<T*>(*slot_);
      }
  };

  /// Move-only description of one node. No widgets are constructed until mounted.
  class Description {
    public:
      Description(Description&&) = default;
      Description& operator=(Description&&) = default;

    protected:
      explicit Description(std::type_index type)
        : type_(type) {
      }

      using Render = std::function<Description()>;
      std::function<Render()> instantiate_;
      std::type_index type_;
      std::optional<std::string> key_;
      std::unique_ptr<ui::Element> (*create_)() = nullptr;
      std::vector<std::unique_ptr<detail::Property>> properties_;
      std::vector<detail::Connect> handlers_;
      std::shared_ptr<ui::Element*> reference_;
      std::vector<Description> children_;
      std::vector<std::string> classes_;
      friend struct detail::Mounted;
      template <std::derived_from<ui::Element>>
      friend class Builder;
  };

  /// Typed builder for an element with a default constructor.
  template <std::derived_from<ui::Element> T>
  class Builder : public Description {
    public:
      /// Describe construction and, for panels, their ordered children.
      template <class... Children>
      explicit Builder(Children&&... children)
        : Description(typeid(T)) {
        static_assert(sizeof...(Children) == 0 || std::derived_from<T, ui::Panel>);
        create_ = []() -> std::unique_ptr<ui::Element> {
          if constexpr (std::same_as<T, ui::Button>) {
            return std::make_unique<T>("");
          } else {
            return std::make_unique<T>();
          }
        };
        (append(std::forward<Children>(children)), ...);
        std::unordered_set<std::string_view> keys;
        for (auto& child : children_) {
          if (child.key_ && !keys.emplace(*child.key_).second) {
            throw std::invalid_argument("Duplicate sibling key");
          }
        }
      }

      /// Match this node by sibling-local identity.
      Builder&& key(std::string value) && {
        key_ = std::move(value);
        return std::move(*this);
      }

      /// Numeric keys share the string key namespace.
      Builder&& key(std::integral auto value) && {
        return std::move(*this).key(std::to_string(value));
      }

      /// Compare owned values and call the setter with fallback on removal.
      template <auto Setter, std::equality_comparable V>
      Builder&& property(V value, V fallback) && {
        auto p =
          std::make_unique<detail::Value<T, Setter, V>>(std::move(value), std::move(fallback));
        return addProperty(std::move(p));
      }

      /// Bind a comparable property directly to reactive reads without rerendering.
      template <auto Setter, std::equality_comparable V>
      Builder&& bind(auto read, V fallback) && {
        return addProperty(
          std::make_unique<detail::Binding<T, Setter, V>>(std::move(read), std::move(fallback)));
      }

      /// Format a shared state value whenever the source changes.
      template <class V, class F>
      Builder&& bindText(State<V> source, F format) && {
        return std::move(*this).template bind<&ui::Element::setText>(
          [source = std::move(source), format = std::move(format)] {
            return std::string(format(source.get()));
          },
          std::string{});
      }

    private:
      Builder&& addProperty(std::unique_ptr<detail::Property> p) {
        if (std::ranges::find(properties_, p->id(), &detail::Property::id) != properties_.end()) {
          throw std::invalid_argument("Duplicate property");
        }
        properties_.push_back(std::move(p));
        return std::move(*this);
      }

    public:
      /// Replace text on change.
      Builder&& text(std::string_view value) && {
        return std::move(*this).template property<&ui::Element::setText>(std::string(value),
          std::string{});
      }

      /// Set inline declarations.
      Builder&& css(std::string_view value) && {
        return std::move(*this).template property<&ui::Element::setCss>(std::string(value),
          std::string{});
      }

      /// Set a stylesheet identifier, independent of the reconciliation key.
      Builder&& id(std::string value) && {
        return std::move(*this).template property<&ui::Element::setId>(std::move(value),
          std::string{});
      }

      /// Append a stylesheet class.
      Builder&& addClass(std::string value) && {
        classes_.push_back(std::move(value));
        return std::move(*this);
      }

      /// Set layout constraints and alignment.
      Builder&& box(Box value) && {
        return std::move(*this).template property<&ui::Element::setBox>(value, Box{});
      }

      /// Request remaining space on the parent's main axis.
      Builder&& expand() && {
        Box value{};
        value.expand = true;
        return std::move(*this).box(value);
      }

      /// Set visibility, defaulting to visible on removal.
      Builder&& visible(bool value) && {
        return std::move(*this).template property<&ui::Element::setVisible>(value, true);
      }

      /// Set enabled state, defaulting to enabled on removal.
      Builder&& enabled(bool value) && {
        return std::move(*this).template property<&ui::Element::setEnabled>(value, true);
      }

      /// Publish the mounted element through a typed reference.
      Builder&& ref(const ElementRef<T>& reference) && {
        reference_ = reference.slot_;
        return std::move(*this);
      }

      /// Subscribe through a dispatcher borrowed from this widget.
      template <class Event, class Select, class F>
      Builder&& on(Select select, F callback) && {
        handlers_.push_back([select, callback = std::move(callback)](ui::Element& element) {
          return std::invoke(select, static_cast<T&>(element)).template subscribe<Event>(callback);
        });
        return std::move(*this);
      }

      /// Subscribe to button clicks or the general element dispatcher.
      template <class Event, class F>
      Builder&& on(F callback) && {
        if constexpr (std::same_as<Event, ui::Clicked>) {
          return std::move(*this).template on<Event>(&T::clicked, std::move(callback));
        } else {
          return std::move(*this).template on<Event>(&T::events, std::move(callback));
        }
      }

    private:
      void append(std::vector<Description> group) {
        for (auto& child : group) {
          append(std::move(child));
        }
      }

      void append(Description child) {
        children_.push_back(std::move(child));
      }
  };

  /// Evaluate the child factory only if selected.
  inline std::vector<Description> If(bool condition, auto&& make) {
    std::vector<Description> result;
    if (condition) {
      result.emplace_back(make());
    }
    return result;
  }

  /// Materialize one child per item in iteration order.
  inline std::vector<Description> ForEach(auto&& items, auto&& make) {
    std::vector<Description> result;
    if constexpr (std::ranges::sized_range<decltype(items)>) {
      result.reserve(std::ranges::size(items));
    }
    for (auto&& item : items) {
      result.emplace_back(make(item));
    }
    return result;
  }

  /// Describe a built-in or custom element.
  template <class T, class... Children>
  auto Element(Children&&... children) {
    return Builder<T>(std::forward<Children>(children)...);
  }

  /// Describe a vertical panel.
  inline auto Panel(auto&&... children) {
    return Element<ui::Panel>(std::forward<decltype(children)>(children)...);
  }

  /// Describe a horizontal toolbar.
  inline auto Toolbar(auto&&... children) {
    return Element<ui::Toolbar>(std::forward<decltype(children)>(children)...);
  }

  /// Describe a label with unmanaged text.
  inline auto Label() {
    return Element<ui::Label>();
  }

  /// Describe a label with managed text.
  inline auto Label(std::string_view text) {
    return Label().text(text);
  }

  /// Describe a button with managed text.
  inline auto Button(std::string_view text) {
    return Element<ui::Button>().text(text);
  }

  namespace detail {
    struct Entry {
        std::string label;
        MenuItemType type;
        bool operator==(const Entry&) const = default;
    };

    struct Group {
        std::string title;
        std::vector<Entry> entries;
        bool operator==(const Group&) const = default;
    };

    inline void populate(ui::MenuBar& bar, const std::vector<Group>& groups) {
      bar.clearMenus();
      for (auto& group : groups) {
        auto& menu = bar.addMenu(group.title);
        for (auto& entry : group.entries) {
          menu.addItem(entry.label, entry.type);
        }
      }
    }
  }  // namespace detail

  /// Description of a native menu command with optional invocation listener.
  struct MenuItem {
      detail::Entry entry;
      std::function<void(const MenuInvoked&)> invoked;

      /// Describe a normal, radio or checkable command.
      explicit MenuItem(std::string label, MenuItemType type = MenuItemType::Normal)
        : entry{std::move(label), type} {
        if (type == MenuItemType::Submenu) {
          throw std::invalid_argument("Expected a menu command");
        }
      }

      /// Subscribe to the native menu invocation.
      MenuItem&& onInvoked(std::function<void(const MenuInvoked&)> callback) && {
        invoked = std::move(callback);
        return std::move(*this);
      }
  };

  /// Describe a separator row.
  inline MenuItem Separator() {
    return MenuItem("", MenuItemType::Separator);
  }

  /// One top-level menu with ordered entries.
  struct Menu {
      std::string title;
      std::vector<MenuItem> items;

      /// Collect menu items under the given title.
      explicit Menu(std::string title, auto... entries)
        : title(std::move(title)),
          items{std::move(entries)...} {
      }
  };

  /// Keep native menu state while titles, labels and item types match.
  inline auto MenuBar(auto... menus) {
    auto builder = Element<ui::MenuBar>();
    std::vector<detail::Group> groups;
    [[maybe_unused]] auto append = [&](Menu& menu) {
      auto& group = groups.emplace_back(std::move(menu.title), std::vector<detail::Entry>{});
      for (auto& item : menu.items) {
        if (item.invoked) {
          auto select = [i = groups.size() - 1, j = group.entries.size()](
                          ui::MenuBar& bar) -> core::EventDispatcher& {
            return bar.menuAt(i).itemAt(j).invoked;
          };
          std::move(builder).template on<MenuInvoked>(select, std::move(item.invoked));
        }
        group.entries.push_back(std::move(item.entry));
      }
    };
    (append(menus), ...);
    return std::move(builder).template property<&detail::populate>(std::move(groups),
      std::vector<detail::Group>{});
  }

  /// A transparent stateful component. Constructor arguments are used only at mount.
  template <class C>
  class Component : public Description {
    public:
      /// Capture copyable constructor inputs by value.
      template <class... Args>
      explicit Component(Args... args)
        : Description(typeid(Component<C>)) {
        instantiate_ = [... args = std::move(args)] {
          return [instance = std::make_shared<C>(args...)]() -> Description {
            return instance->render();
          };
        };
      }

      /// Give a component stable sibling identity.
      Component&& key(std::string value) && {
        key_ = std::move(value);
        return std::move(*this);
      }

      /// Numeric keys share the string key namespace.
      Component&& key(std::integral auto value) && {
        return std::move(*this).key(std::to_string(value));
      }
  };

  namespace detail {
    // Internal retained record. The widget is borrowed from Context or Panel.
    struct Mounted {
        Branch branch;
        Description previous;
        Description::Render render;
        std::shared_ptr<detail::Dependency> dependency;
        std::unique_ptr<Mounted> output;
        ui::Element* widget{};
        std::vector<std::unique_ptr<Mounted>> children;
        std::vector<core::EventConnection> connections;

        Mounted(std::type_index type, Branch& parent)
          : branch{&parent},
            previous(type) {
        }

        ~Mounted() {
          detachReference();
        }

        void detachReference() {
          if (previous.reference_ && *previous.reference_ == widget) {
            *previous.reference_ = nullptr;
          }
        }

        bool matches(const Description& next) const {
          return previous.type_ == next.type_ && previous.key_ == next.key_;
        }

        void configure(Description& next) {
          connections.clear();
          for (auto& old : previous.properties_) {
            if (std::ranges::find(next.properties_, old->id(), &detail::Property::id)
              == next.properties_.end()) {
              old->apply(*widget, true);
            }
          }
          for (auto& property : next.properties_) {
            property->evaluate(branch);
            auto old =
              std::ranges::find(previous.properties_, property->id(), &detail::Property::id);
            if (old == previous.properties_.end() || !property->same(**old)) {
              property->apply(*widget, false);
            }
          }
          if (previous.classes_ != next.classes_) {
            widget->setClasses(next.classes_);
          }
          for (auto& connect : next.handlers_) {
            connections.push_back(connect(*widget));
          }
          next.handlers_.clear();
        }

        ui::Element& actual() const {
          return output ? output->actual() : *widget;
        }

        void evaluate(Context& context, ui::Panel* parent) {
          auto next = [&] {
            detail::Evaluation evaluation(dependency, branch);
            return render();
          }();
          patch(output, std::move(next), context, parent, branch);
        }

        void refresh(Context& context, ui::Panel* parent) {
          if (!std::exchange(branch.dirty, false)) {
            return;
          }
          if (render) {
            if (dependency->dirty) {
              evaluate(context, parent);
            } else {
              output->refresh(context, parent);
            }
            return;
          }
          for (auto& property : previous.properties_) {
            property->refresh(*widget, branch);
          }
          for (std::size_t i = 0; i < children.size(); ++i) {
            auto* panel = static_cast<ui::Panel*>(widget);
            if (!children[i]->branch.dirty) {
              continue;
            }
            children[i]->refresh(context, panel);
            panel->moveChild(children[i]->actual(), i);
          }
        }

        void reconcileChildren(Context& context, std::vector<Description> descriptions) {
          auto& panel = static_cast<ui::Panel&>(*widget);
          std::unordered_map<std::string_view, std::size_t> keyed;
          for (std::size_t i = 0; i < children.size(); ++i) {
            if (auto& key = children[i]->previous.key_) {
              keyed.emplace(*key, i);
            }
          }

          // Resolve all borrowed keys before moving or destroying old descriptions.
          std::vector<std::unique_ptr<Mounted>> ordered(descriptions.size());
          for (std::size_t i = 0; i < descriptions.size(); ++i) {
            auto& next = descriptions[i];
            auto index = i;
            if (next.key_) {
              auto found = keyed.find(*next.key_);
              if (found == keyed.end()) {
                continue;
              }
              index = found->second;
            }
            if (index < children.size() && children[index] && children[index]->matches(next)) {
              ordered[i] = std::move(children[index]);
            }
          }
          for (auto& old : children) {
            if (!old) {
              continue;
            }
            auto& element = old->actual();
            old.reset();
            panel.remove(element);
          }
          children = std::move(ordered);
          for (std::size_t i = 0; i < descriptions.size(); ++i) {
            patch(children[i], std::move(descriptions[i]), context, &panel, branch);
            panel.moveChild(children[i]->actual(), i);
          }
        }

        static void patch(std::unique_ptr<Mounted>& slot,
          Description next,
          Context& context,
          ui::Panel* parent,
          Branch& pending) {
          if (!slot || !slot->matches(next)) {
            if (slot && parent) {
              auto& old = slot->actual();
              slot.reset();
              parent->remove(old);
            }
            slot = std::make_unique<Mounted>(next.type_, pending);
            if (next.instantiate_) {
              slot->render = next.instantiate_();
              next.instantiate_ = {};
              slot->previous = std::move(next);
              slot->evaluate(context, parent);
              return;
            }
            auto element = next.create_();
            slot->widget = element.get();
            if (parent) {
              parent->add(std::move(element));
            } else {
              context.setRoot(std::move(element));
            }
          }
          if (slot->render) {
            slot->refresh(context, parent);
            return;
          }
          slot->branch.dirty = false;
          slot->configure(next);
          if (!slot->children.empty() || !next.children_.empty()) {
            slot->reconcileChildren(context, std::move(next.children_));
          }
          slot->detachReference();
          if (next.reference_) {
            *next.reference_ = slot->widget;
          }
          slot->previous = std::move(next);
        }
    };

    struct Tree final : UpdateDriver {
        Context& context;
        Branch updates;
        std::unique_ptr<Mounted> root;
        std::optional<Description> pending;
        bool clear{};

        explicit Tree(Context& context)
          : context(context) {
        }

      private:
        void update() override {
          try {
            flush();
          } catch (...) {
            // A throwing setter may have partially modified the native tree.
            root.reset();
            context.setRoot(nullptr);
            throw;
          }
        }

        void flush() {
          bool refresh = std::exchange(updates.dirty, false);
          if (clear) {
            clear = false;
            root.reset();
            context.setRoot(nullptr);
          }
          if (pending) {
            auto next = std::move(*pending);
            pending.reset();
            Mounted::patch(root, std::move(next), context, nullptr, updates);
          } else if (refresh && root) {
            root->refresh(context, nullptr);
          }
        }
    };
  }  // namespace detail

  /// Install content on an empty or declaratively managed context.
  inline void setContent(Context& context, Description description) {
    auto* tree = dynamic_cast<detail::Tree*>(context.driver());
    if (!tree) {
      context.setDriver(std::make_unique<detail::Tree>(context));
      tree = static_cast<detail::Tree*>(context.driver());
    }
    tree->clear = false;
    tree->pending = std::move(description);
    context.update();
  }

  /// Mount a component into a context, retaining a matching existing instance.
  template <class C, class... Args>
  void mount(Context& context, Args&&... args) {
    setContent(context, Component<C>(std::forward<Args>(args)...));
  }

  /// Release the declarative root at the next safe opportunity.
  inline void unmount(Context& context) {
    if (auto* tree = dynamic_cast<detail::Tree*>(context.driver())) {
      tree->pending.reset();
      tree->clear = true;
      context.update();
    }
  }
}  // namespace ladybyte::ui::declarative
