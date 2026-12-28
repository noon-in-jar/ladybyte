#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_declarative.h>
#else
#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative/state.h>
#include <ladybyte/ui/menu/menu_bar.h>

#include <algorithm>
#include <functional>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <variant>

/// Optional main-thread descriptions, components and retained tree updates.
namespace ladybyte::ui::declarative {
  using ui::FocusGained;
  using ui::FocusIn;
  using ui::FocusLost;
  using ui::FocusOut;
  using ui::ImageFit;
  using ui::Placement;
  using ui::PlacementAlignment;
  using ui::Input;
  using ui::PointerDown;
  using ui::PointerMove;
  using ui::PointerUp;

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
          if constexpr (std::equality_comparable<V>) {
            return p && p->value == value;
          }
          // Reinstall callbacks on reconciliation to refresh their captures.
          return false;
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

    using ImageSource = std::variant<graphics::ImageResource, std::string>;
    inline void setImageSource(ui::Image& image, ImageSource value) {
      std::visit([&](auto&& source) { image.setSource(std::move(source)); }, std::move(value));
    }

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
      /// Carry dependencies to the retained widget without loading during render.
      void styles(const std::vector<std::string>& globals, const std::vector<std::string>& scoped) {
        globals_.insert(globals_.end(), globals.begin(), globals.end());
        if (!scoped_) {
          scoped_ = scoped;
        }
      }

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
      std::function<void(ui::Element&)> afterChildren_;
      std::vector<std::string> classes_, globals_;
      std::optional<std::vector<std::string>> scoped_;
      friend struct detail::Mounted;
      template <std::derived_from<ui::Element>>
      friend class Builder;
  };

  /// Annotate a single description or each root of a fragment.
  template <class T>
  T withStyles(T value,
    const std::vector<std::string>& globals,
    const std::vector<std::string>& scoped) {
    if constexpr (std::same_as<T, std::vector<Description>>) {
      for (auto& item : value) {
        item.styles(globals, scoped);
      }
    } else {
      value.styles(globals, scoped);
    }
    return value;
  }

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

      /// Run synchronously after child reconciliation. Defer structural changes.
      template <class F>
      Builder&& afterChildren(F callback) && {
        afterChildren_ = [callback = std::move(callback)](ui::Element& element) {
          callback(static_cast<T&>(element));
        };
        return std::move(*this);
      }

      /// Override automatic traversal by target ID.
      Builder&& focusLeft(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Left>>(std::move(id),
            std::string{});
      }

      /// Override automatic traversal by target ID.
      Builder&& focusRight(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Right>>(std::move(id),
            std::string{});
      }

      /// Override automatic traversal by target ID.
      Builder&& focusUp(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Up>>(std::move(id),
            std::string{});
      }

      /// Override automatic traversal by target ID.
      Builder&& focusDown(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Down>>(std::move(id),
            std::string{});
      }

      /// Override automatic traversal by target ID.
      Builder&& focusNext(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Next>>(std::move(id),
            std::string{});
      }

      /// Override automatic traversal by target ID.
      Builder&& focusPrevious(std::string id) && {
        return std::move(*this)
          .template property<&ui::Element::setFocusNeighbor<FocusDirection::Previous>>(
            std::move(id),
            std::string{});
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
      template <auto Setter, class V>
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
      /// Bind text to a shared string or numeric value.
      template <class V>
      Builder&& bindText(State<V> source) && {
        return std::move(*this).bindText(std::move(source), [](const V& value) {
          if constexpr (std::constructible_from<std::string, const V&>) {
            return std::string(value);
          } else {
            return std::to_string(value);
          }
        });
      }

      /// Bind text to a copyable formatter which reads reactive state.
      template <std::invocable F>
      Builder&& bindText(F read) && {
        return std::move(*this).template bind<&ui::Element::setText>(
          [read = std::move(read)] {
            return std::string(read());
          },
          std::string{});
      }

      /// Bind visibility to shared state without rebuilding children.
      Builder&& bindVisible(State<bool> source) && {
        return std::move(*this).template bind<&ui::Element::setVisible>(
          [source] {
            return source.get();
          },
          true);
      }

      /// Bind enabled state to shared state without rebuilding children.
      Builder&& bindEnabled(State<bool> source) && {
        return std::move(*this).template bind<&ui::Element::setEnabled>(
          [source] {
            return source.get();
          },
          true);
      }

      /// Replace author data-* attributes on the retained widget.
      Builder&& dataAttributes(ui::DataAttributes value) && {
        return std::move(*this).template property<&ui::Element::setDataAttributes>(
          ui::detail::normalizeDataAttributes(std::move(value)),ui::DataAttributes{});
      }

      /// Append whitespace-separated stylesheet classes.
      Builder&& classes(std::string_view names) && {
        constexpr std::string_view whitespace = " \t\n\r\f";
        auto i = names.find_first_not_of(whitespace);
        while (i != names.npos) {
          auto end = names.find_first_of(whitespace, i);
          classes_.emplace_back(names.substr(i, end - i));
          i = names.find_first_not_of(whitespace, end);
        }
        return std::move(*this);
      }

      /// Name a successful form control (independent of its style ID).
      Builder&& columnSpan(int value) && {
        return std::move(*this).template property<&ui::Element::setColumnSpan>(value,1);
      }
      Builder&& headerScope(std::string value) && {
        return std::move(*this).template property<&ui::Element::setHeaderScope>(std::move(value), std::string{});
      }
      Builder&& formName(std::string value) && {
        return std::move(*this).template property<&ui::Element::setFormName>(std::move(value), std::string{});
      }
      Builder&& labelFor(std::string id) && requires std::derived_from<T, ui::Label> {
        return std::move(*this).template property<&ui::Label::setLabelFor>(std::move(id), std::string{});
      }
      Builder&& role(ButtonRole role) && requires std::same_as<T, ui::Button> {
        return std::move(*this).template property<&ui::Button::setRole>(role, ButtonRole::Action);
      }
      template<class F>
      Builder&& onSubmit(F callback) && requires std::same_as<T, ui::Form> {
        return std::move(*this).template on<ui::FormSubmitted>(std::move(callback));
      }
      template<class F>
      Builder&& onReset(F callback) && requires std::same_as<T, ui::Form> {
        return std::move(*this).template on<ui::FormReset>(std::move(callback));
      }

      /// Subscribe to clicks with either an event callback or a nullary action.
      template <class F>
      Builder&& onClick(F callback) && {
        if constexpr (std::invocable<F&, const ui::Clicked&>) {
          return std::move(*this).template on<ui::Clicked>(std::move(callback));
        } else {
          return std::move(*this).template on<ui::Clicked>(
            [callback = std::move(callback)](const ui::Clicked&) mutable {
              callback();
            });
        }
      }

      /// Observe activation of one of this text element's inline links.
      template <class F>
      Builder&& onLinkActivated(F callback) && requires std::derived_from<T, ui::Label> {
        return std::move(*this).template on<ui::LinkActivated>(std::move(callback));
      }

      /// Set the checked state silently.
      Builder&& checked(bool value) &&
        requires std::derived_from<T, ui::Toggle>
      {
        return std::move(*this).template property<&ui::detail::ToggleModel::setChecked>(value, false);
      }

      /// Bind the checked state to a shared boolean.
      Builder&& bindChecked(State<bool> value) &&
        requires std::derived_from<T, ui::Toggle>
      {
        return std::move(*this).template bind<&ui::detail::ToggleModel::setChecked>(
          [value] {
            return value.get();
          },
          false);
      }

      Builder&& defaultChecked(bool value) && requires (std::same_as<T, ui::CheckBox> || std::same_as<T, ui::RadioButton>) {
        return std::move(*this).template property<&T::setDefaultChecked>(value,false);
      }

      Builder&& bindDefaultChecked(State<bool> value) && requires (std::same_as<T, ui::CheckBox> || std::same_as<T, ui::RadioButton>) {
        return std::move(*this).template bind<&T::setDefaultChecked>([value]{return value.get();},false);
      }

      Builder&& indeterminate(bool value) && requires (std::same_as<T, ui::CheckBox> || std::same_as<T, ui::ProgressBar>) {
        return std::move(*this).template property<&T::setIndeterminate>(value, false);
      }

      Builder&& bindIndeterminate(State<bool> value) && requires (std::same_as<T, ui::CheckBox> || std::same_as<T, ui::ProgressBar>) {
        return std::move(*this).template bind<&T::setIndeterminate>([value]{return value.get();},false);
      }

      /// Select a sibling-local radio group before setting its checked state.
      Builder&& group(std::string name) &&
        requires std::same_as<T, ui::RadioButton>
      {
        return configureFirst<&ui::detail::RadioGroupModel::setGroup>(std::move(name), std::string{});
      }

      /// Set numeric bounds before applying a value.
      Builder&& range(ui::Range limits) &&
        requires std::derived_from<T, ui::RangeControl>
      {
        return configureFirst<static_cast<void (ui::detail::RangeModel::*)(ui::Range)>(
          &ui::detail::RangeModel::setRange)>(limits, ui::Range{});
      }

      /// Synchronize user edits and reactive UTF-8 assignments in both directions.
      Builder&& bindValue(State<std::string> value) &&
        requires std::derived_from<T, ui::TextInput>
      {
        auto [read, write] = detail::textValueBinding(std::move(value));
        std::move(*this).template on<ui::TextChanged>(std::move(write));
        return std::move(*this).template bind<&ui::TextInput::setValue>(
          std::move(read), std::string{});
      }

      /// Listen for submission by Enter.
      template <class F>
      Builder&& onSubmit(F callback) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template on<ui::Submitted>(std::move(callback));
      }

      /// Assign committed text silently.
      Builder&& value(std::string input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setValue>(std::move(input),
          std::string{});
      }

      /// Set the empty field hint.
      Builder&& placeholder(std::string input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setPlaceholder>(std::move(input),
          std::string{});
      }

      /// Prevent editing while allowing selection.
      Builder&& readOnly(bool input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setReadOnly>(std::move(input),
          false);
      }

      /// Limit user input by grapheme count.
      Builder&& maxLength(std::size_t input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setMaxLength>(std::move(input),
          std::size_t{});
      }

      /// Mask graphemes and disable copying.
      Builder&& password(bool input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setPassword>(std::move(input),
          false);
      }

      /// Select semantic input syntax and platform editor hints.
      Builder&& inputKind(ui::InputKind kind) && requires std::derived_from<T, ui::TextInput> {
        return std::move(*this).template configureFirst<&ui::TextInput::setInputKind>(kind, ui::InputKind::Text);
      }

      /// Require a nonempty value before submission.
      Builder&& required(bool value = true) && requires std::derived_from<T, ui::TextInput> {
        return std::move(*this).template property<&ui::TextInput::setRequired>(value, false);
      }

      /// Check the proposed value before committing.
      Builder&& validator(ui::TextInput::Validator input) &&
        requires std::derived_from<T, ui::TextInput>
      {
        return std::move(*this).template property<&ui::TextInput::setValidator>(std::move(input),
          ui::TextInput::Validator{});
      }

      /// Enable line wrapping.
      Builder&& wrap(bool input) &&
        requires std::derived_from<T, ui::TextArea>
      {
        return std::move(*this).template property<&ui::TextArea::setWrap>(std::move(input),
          false);
      }

      /// Insert Tab instead of navigating.
      Builder&& acceptTab(bool input) &&
        requires std::derived_from<T, ui::TextArea>
      {
        return std::move(*this).template property<&ui::TextArea::setAcceptTab>(std::move(input),
          false);
      }

      /// Insert a newline on Enter.
      Builder&& acceptEnter(bool input) &&
        requires std::derived_from<T, ui::TextArea>
      {
        return std::move(*this).template property<&ui::TextArea::setAcceptEnter>(std::move(input),
          true);
      }

      /// Set a palette color or calendar date silently.
      template <class V>
        requires (std::same_as<T, ui::ColorPicker> || std::same_as<T, ui::DatePicker>)
      Builder&& value(V input) && {
        return std::move(*this).template property<&T::setValue>(input, T::defaultValue);
      }

      /// Follow the model's color or date.
      template <class V>
        requires (std::same_as<T, ui::ColorPicker> || std::same_as<T, ui::DatePicker>)
      Builder&& bindValue(State<V> input) && {
        return std::move(*this).template bind<&T::setValue>(
          [input] { return input.get(); }, T::defaultValue);
      }

      /// Set a numeric value silently.
      Builder&& value(double number) &&
        requires std::derived_from<T, ui::RangeControl>
      {
        return std::move(*this).template property<&ui::RangeControl::setValue>(number, 0.);
      }

      /// Refresh a numeric control when the shared number changes.
      template <class V>
      Builder&& bindValue(State<V> number) &&
        requires std::derived_from<T, ui::RangeControl>
      {
        return std::move(*this).template bind<&ui::RangeControl::setValue>(
          [number] {
            return double(number.get());
          },
          0.);
      }

      /// Install owned choices before selecting an index.
      Builder&& items(std::vector<std::string> labels) &&
        requires std::derived_from<T, ui::ComboBox>
      {
        Choices entries;
        entries.reserve(labels.size());
        for (auto& label : labels) entries.emplace_back(ui::Option(std::move(label)));
        return configureFirst<&ui::detail::SelectionModel::setOptions>(std::move(entries), Choices{});
      }

      /// Install structured option and group values before selecting an index.
      Builder&& options(Choices entries) && requires std::derived_from<T, ui::ComboBox> {
        return configureFirst<&ui::detail::SelectionModel::setOptions>(std::move(entries), Choices{});
      }

      Builder&& suggestions(ui::Datalist entries) && requires std::same_as<T, ui::TextInput> {
        return std::move(*this).template property<&ui::TextInput::setSuggestions>(std::move(entries), ui::Datalist{});
      }

      /// Select an item or clear selection with -1.
      Builder&& selectedIndex(int index) &&
        requires std::derived_from<T, ui::ComboBox>
      {
        return std::move(*this).template property<&ui::detail::SelectionModel::setSelectedIndex>(index, -1);
      }

      /// Bind the selected index. The model must provide a valid index or -1.
      Builder&& bindSelectedIndex(State<int> index) &&
        requires std::derived_from<T, ui::ComboBox>
      {
        return std::move(*this).template bind<&ui::detail::SelectionModel::setSelectedIndex>(
          [index] {
            return index.get();
          },
          -1);
      }

      /// Set the tooltip show delay.
      Builder&& delay(std::chrono::milliseconds duration) &&
        requires std::same_as<T, ui::Tooltip>
      {
        return std::move(*this).template property<&T::setDelay>(duration,
          std::chrono::milliseconds{500});
      }

      /// Set the tooltip hide delay.
      Builder&& hideDelay(std::chrono::milliseconds duration) &&
        requires std::same_as<T, ui::Tooltip>
      {
        return std::move(*this).template property<&T::setHideDelay>(duration,
          std::chrono::milliseconds{});
      }

      /// Block background input while the dialog is open.
      Builder&& modal(bool value) &&
        requires std::same_as<T, ui::Dialog>
      {
        return std::move(*this).template property<&T::setModal>(value, false);
      }

      /// Observe opening.
      template <class F>
      Builder&& onOpen(F callback) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template on<ui::Opened>(std::move(callback));
      }

      /// Observe closing.
      template <class F>
      Builder&& onClose(F callback) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template on<ui::Closed>(std::move(callback));
      }

      template<class F>
      Builder&& onToggle(F callback) && requires std::same_as<T,ui::Details> {
        return std::move(*this).template on<ui::DisclosureChanged>(std::move(callback));
      }
      Builder&& open(bool value) && requires std::same_as<T,ui::Details> {
        return std::move(*this).template property<&ui::Details::setOpen>(value,false);
      }
      Builder&& bindOpen(State<bool> value) && requires std::same_as<T,ui::Details> {
        std::move(*this).onToggle([value](const ui::DisclosureChanged& e){value.set(e.open);});
        return std::move(*this).template bind<&ui::Details::setOpen>([value]{return value.get();},false);
      }

      /// Bind visibility and propagate dismissal to shared state.
      Builder&& bindOpen(State<bool> value) &&
        requires std::derived_from<T, ui::Popup>
      {
        std::move(*this).onOpen([value](const ui::Opened&) { value.set(true); });
        std::move(*this).onClose([value](const ui::Closed&) { value.set(false); });
        return std::move(*this).template bind<&ui::Popup::setOpen>(
          [value] { return value.get(); }, false);
      }

      /// Set visibility.
      Builder&& open(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setOpen>(value, false);
      }

      /// Close on an outside press.
      Builder&& dismissOnOutsideClick(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setDismissOnOutsideClick>(value,
          !std::same_as<T, ui::Dialog>);
      }

      /// Close on Escape.
      Builder&& dismissOnEscape(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setDismissOnEscape>(value, true);
      }

      /// Request initial focus.
      Builder&& focusOnOpen(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setFocusOnOpen>(value,
          std::same_as<T, ui::Dialog>);
      }

      /// Install a presentation hook for an external transition driver.
      Builder&& presentation(ui::Portal::Presentation value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setPresentation>(std::move(value),
          ui::Portal::Presentation{});
      }

      /// Choose a named context destination.
      Builder&& destination(std::string value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setDestination>(std::move(value),
          std::string{});
      }

      /// Set stacking priority.
      Builder&& priority(int value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setPriority>(std::move(value), 0);
      }

      /// Align across the edge.
      Builder&& alignment(PlacementAlignment value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setAlignment>(std::move(value),
          PlacementAlignment::Start);
      }

      /// Offset across and outward from an edge.
      Builder&& offset(Vec2 value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setOffset>(std::move(value), Vec2{});
      }

      /// Inset the available viewport.
      Builder&& viewportPadding(float value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setViewportPadding>(std::move(value),
          0.f);
      }

      /// Try alternative placements in order.
      Builder&& fallbacks(std::vector<Placement> value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setFallbacks>(std::move(value),
          std::vector<Placement>{});
      }

      /// Try alternatives on overflow.
      Builder&& flip(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setFlip>(std::move(value), true);
      }

      /// Keep the origin within available bounds.
      Builder&& shift(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setShift>(std::move(value), true);
      }

      /// Match anchor width.
      Builder&& matchWidth(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setMatchWidth>(std::move(value),
          false);
      }

      /// Match anchor height.
      Builder&& matchHeight(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setMatchHeight>(std::move(value),
          false);
      }

      /// Constrain size to the chosen side.
      Builder&& fitAvailable(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setFitAvailable>(std::move(value),
          false);
      }

      /// Let pointer input reach lower layers.
      Builder&& passThrough(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setPassThrough>(std::move(value),
          std::same_as<T, ui::TooltipContent>);
      }

      /// Allow input and focus.
      Builder&& interactive(bool value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setInteractive>(std::move(value),
          !std::same_as<T, ui::TooltipContent>);
      }

      /// Retest outside presses after closing.
      Builder&& forwardOutsidePress(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setForwardOutsidePress>(
          std::move(value),
          false);
      }

      /// Retain the closing presentation until finishExit.
      Builder&& deferExit(bool value) &&
        requires std::derived_from<T, ui::Popup>
      {
        return std::move(*this).template property<&ui::Popup::setDeferExit>(std::move(value),
          false);
      }

      /// Resolve a mounted anchor without retaining its element.
      template <class U>
      Builder&& anchor(ElementRef<U> ref) &&
        requires std::derived_from<T, ui::Portal>
      {
        ui::Portal::Anchor read = [ref] { return ref.get(); };
        return std::move(*this).template property<&ui::Portal::setAnchor>(std::move(read),
          ui::Portal::Anchor{});
      }

      /// Place at a fixed context rectangle.
      Builder&& anchorRect(Rect value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setAnchorRect>(value, Rect{});
      }

      /// Set the preferred side of an anchor.
      Builder&& placement(Placement value) &&
        requires std::derived_from<T, ui::Portal>
      {
        return std::move(*this).template property<&ui::Portal::setPlacement>(value,
          std::same_as<T, ui::Dialog>             ? Placement::Center
            : std::derived_from<T, ui::Popup>     ? Placement::Bottom
            : std::same_as<T, ui::TooltipContent> ? Placement::Top
                                                  : Placement::Absolute);
      }

      /// Enable scrolling in this element.
      Builder&& scrollable(bool value) && {
        return std::move(*this).template property<&ui::Element::setScrollable>(value, false);
      }

      /// Reflow the existing panel without replacing its children.
      Builder&& orientation(Orientation axis) &&
        requires (std::same_as<T, ui::Panel> || std::same_as<T, ui::Toolbar>)
      {
        return std::move(*this).template property<&ui::Panel::setOrientation>(axis,
          std::same_as<T, ui::Toolbar> ? Orientation::Horizontal : Orientation::Vertical);
      }

      /// Choose the scrollbar axis.
      Builder&& orientation(Orientation axis) &&
        requires std::same_as<T, ui::ScrollBar>
      {
        return std::move(*this).template property<&T::setOrientation>(axis, Orientation::Vertical);
      }

      /// Draw the scrollbar over content.
      Builder&& overlay(bool value) &&
        requires std::same_as<T, ui::ScrollBar>
      {
        return std::move(*this).template property<&T::setOverlay>(value, false);
      }

      /// Choose horizontal or vertical rule placement.
      Builder&& orientation(Orientation axis) &&
        requires std::same_as<T, ui::Separator>
      {
        return std::move(*this).template property<&T::setOrientation>(axis,
          Orientation::Horizontal);
      }

      Builder&& accept(std::string value) && requires std::same_as<T, ui::FileInput> {
        return std::move(*this).template property<&T::setAccept>(std::move(value), std::string{});
      }
      Builder&& multiple(bool value) && requires std::same_as<T, ui::FileInput> {
        return std::move(*this).template property<&T::setMultiple>(value, false);
      }
      Builder&& onCancel(auto callback) && requires std::same_as<T, ui::FileInput> {
        return std::move(*this).template on<FileSelectionCancelled>(std::move(callback));
      }
      Builder&& onError(auto callback) && requires std::same_as<T, ui::FileInput> {
        return std::move(*this).template on<FileSelectionFailed>(std::move(callback));
      }
      /// Subscribe to this control's typed user-change event.
      template <class F>
      Builder&& onChange(F callback) && {
        return std::move(*this).template on<typename T::ChangeEvent>(std::move(callback));
      }

      /// Retain a decoded image.
      Builder&& source(graphics::ImageResource value) &&
        requires std::same_as<T, ui::Image>
      {
        return std::move(*this).template property<&detail::setImageSource>(
          detail::ImageSource{std::move(value)}, detail::ImageSource{});
      }

      /// Resolve a public bundle URI through the context's image loader.
      template <std::convertible_to<std::string_view> S>
      Builder&& source(S&& value) &&
        requires std::derived_from<T, ui::Image>
      {
        if constexpr (std::is_pointer_v<std::remove_reference_t<S>>) {
          if (!value) throw std::invalid_argument("Null image URI");
        }
        std::string uri(std::string_view(std::forward<S>(value)));
        ui::detail::validateImageUri(uri);
        return std::move(*this).template property<&detail::setImageSource>(
          detail::ImageSource{std::move(uri)}, std::same_as<T,ui::Picture> ? detail::ImageSource{std::string{}} : detail::ImageSource{});
      }

      Builder&& sources(Sources value) && requires std::same_as<T,ui::Picture> {
        ui::detail::validatePictureSources(value);
        return std::move(*this).template property<&ui::Image::setSources>(std::move(value),Sources{});
      }
      Builder&& src(std::string value) && requires std::derived_from<T,ui::Image> {
        return std::move(*this).source(std::move(value));
      }
      /// Semantic alternative text (metadata on the native renderer).
      Builder&& alt(std::string value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&ui::detail::ImageModel::setAlt>(
          std::move(value), std::string{});
      }

      /// Choose source pixels.
      Builder&& sourceRect(std::optional<core::Rect<int>> value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&T::setSourceRect>(std::move(value),
          std::optional<core::Rect<int>>{});
      }

      /// Choose image sizing.
      Builder&& fit(ImageFit value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&ui::detail::ImageModel::setFit>(std::move(value),
          ImageFit::Contain);
      }

      /// Position the image.
      Builder&& alignment(Vec2 value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&T::setAlignment>(std::move(value),
          Vec2{0.5f, 0.5f});
      }

      /// Adjust image opacity.
      Builder&& opacity(float value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&T::setOpacity>(std::move(value),
          float{1});
      }

      /// Select image sampling.
      Builder&& filter(graphics::Filter value) &&
        requires std::derived_from<T, ui::Image>
      {
        return std::move(*this).template property<&T::setFilter>(std::move(value),
          graphics::Filter::Bilinear);
      }

      /// Install a local custom drawing callback.
      Builder&& onPaint(ui::Canvas::Painter paint) &&
        requires std::same_as<T, ui::Canvas>
      {
        return std::move(*this).template property<&T::setPainter>(std::move(paint),
          ui::Canvas::Painter{});
      }

      /// Supply intrinsic content sizing.
      Builder&& onMeasure(ui::Canvas::Measure measure) &&
        requires std::same_as<T, ui::Canvas>
      {
        return std::move(*this).template property<&T::setMeasure>(std::move(measure),
          ui::Canvas::Measure{});
      }

      /// Replace text on change.
      Builder&& text(std::string_view value) && {
        return std::move(*this).template property<&ui::Element::setText>(std::string(value),
          std::string{});
      }

      /// Set a presentation direction; nullopt restores inheritance.
      Builder&& direction(std::optional<Direction> value) && {
        return std::move(*this).template property<&ui::Element::setDirection>(value,
          std::optional<Direction>{});
      }


      /// Set the authored language; nullopt restores inheritance.
      Builder&& lang(std::optional<std::string> value) && {
        return std::move(*this).template property<&ui::Element::setLanguage>(
          std::move(value), std::optional<std::string>{});
      }

      /// Set inline runs without creating any child widgets.
      Builder&& richText(core::RichText value) && requires std::derived_from<T, ui::Label> {
        return std::move(*this).template property<&ui::Element::setRichText>(std::move(value), core::RichText{});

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

      /// Override the widget focus default.
      Builder&& focusable(std::optional<bool> value) && {
        return std::move(*this).template property<&ui::Element::setFocusable>(value,
          std::optional<bool>{});
      }

      /// Set keyboard traversal priority.
      Builder&& tabIndex(int value) && {
        return std::move(*this).template property<&ui::Element::setTabIndex>(
          std::optional<int>{value},
          std::optional<int>{});
      }

      /// Request initial focus.
      Builder&& autoFocus(bool value) && {
        return std::move(*this).template property<&ui::Element::setAutoFocus>(value, false);
      }

      /// Keep focus within this scope.
      Builder&& trap(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setTrap>(value, false);
      }

      /// Keep navigation within this scope.
      Builder&& contain(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setContain>(value, false);
      }

      /// Cycle traversal at this boundary.
      Builder&& wrap(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setWrap>(value, true);
      }

      /// Restore previous focus on exit.
      Builder&& restoreFocus(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setRestoreFocus>(value,
          std::derived_from<T, ui::Popup>);
      }

      /// Search eligible descendants by keyboard prefix.
      Builder&& typeAhead(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setTypeAhead>(value, false);
      }

      /// Enable scope policies.
      Builder&& active(bool value) &&
        requires std::derived_from<T, ui::FocusScope>
      {
        return std::move(*this).template property<&ui::FocusScope::setActive>(value, true);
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
      // Establish constraints before dependent values, regardless of call order.
      template <auto Setter, class V>
      Builder&& configureFirst(V value, V fallback) {
        std::move(*this).template property<Setter>(std::move(value), std::move(fallback));
        std::rotate(properties_.begin(), properties_.end() - 1, properties_.end());
        return std::move(*this);
      }

      void append(std::vector<Description> group) {
        for (auto& child : group) {
          append(std::move(child));
        }
      }

      void append(Description child) {
        children_.push_back(std::move(child));
      }
  };

  namespace detail {
    inline void collect(std::vector<Description>& out, Description child) {
      out.push_back(std::move(child));
    }

    inline void collect(std::vector<Description>& out, std::vector<Description> children) {
      for (auto& child : children) {
        out.push_back(std::move(child));
      }
    }
  }  // namespace detail

  /// Flatten descriptions into an ordered sibling group without creating a widget.
  inline std::vector<Description> Fragment(auto&&... children) {
    std::vector<Description> result;
    (detail::collect(result, std::forward<decltype(children)>(children)), ...);
    return result;
  }

  /// Evaluate the child factory only if selected.
  inline std::vector<Description> If(bool condition, auto&& make) {
    if (condition) {
      return Fragment(make());
    }
    return {};
  }

  /// Evaluate exactly one factory. Either can return a fragment.
  inline std::vector<Description> IfElse(bool condition, auto&& yes, auto&& no) {
    return condition ? Fragment(yes()) : Fragment(no());
  }

  /// Materialize children in iteration order.
  inline std::vector<Description> ForEach(auto&& items, auto&& make) {
    std::vector<Description> result;
    if constexpr (std::ranges::sized_range<decltype(items)>) {
      result.reserve(std::ranges::size(items));
    }
    for (auto&& item : items) {
      detail::collect(result, make(item));
    }
    return result;
  }

  /// Describe a built-in or custom element.
  template <class T, class... Children>
  auto Element(Children&&... children) {
    return Builder<T>(std::forward<Children>(children)...);
  }

  /// Describe a focus boundary with arbitrary panel children.
  inline auto FocusScope(auto&&... children) {
    return Element<ui::FocusScope>(std::forward<decltype(children)>(children)...);
  }

  /// Present logical children in the context overlay layer.
  inline auto Portal(auto&&... children) {
    return Element<ui::Portal>(std::forward<decltype(children)>(children)...);
  }

  /// Describe a dismissible nonmodal popup.
  inline auto Popup(auto&&... children) {
    return Element<ui::Popup>(std::forward<decltype(children)>(children)...);
  }

  /// Alias for Popup; same dismissal and state contract.
  inline auto Popover(auto&&... children) { return Popup(std::forward<decltype(children)>(children)...); }

  /// Describe an in-context dialog.
  inline auto Dialog(auto&&... children) {
    return Element<ui::Dialog>(std::forward<decltype(children)>(children)...);
  }

  /// Group an owner with its floating hint.
  inline auto Tooltip(auto&&... children) {
    return Element<ui::Tooltip>(std::forward<decltype(children)>(children)...);
  }

  /// Describe arbitrary noninteractive floating hint content.
  inline auto TooltipContent(auto&&... children) {
    return Element<ui::TooltipContent>(std::forward<decltype(children)>(children)...);
  }

  /// Describe a vertical panel.
  inline auto Panel(auto&&... children) {
    return Element<ui::Panel>(std::forward<decltype(children)>(children)...);
  }

  // LBX text literals are accepted as label children until rich inline
  // text flow is implemented. No raw HTML is interpreted by native widgets.
  inline auto semanticChild(auto&& child) {
    if constexpr (std::convertible_to<decltype(child), std::string_view>)
      return Element<ui::Label>().text(std::string_view(child));
    else
      return std::forward<decltype(child)>(child);
  }

  inline auto Details(auto&&... children) {
    return Element<ui::Details>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Summary(std::string_view text = {}) { return Element<ui::Summary>().text(text); }
  inline auto Table(auto&&... children) {
    return Element<ui::Table>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Caption(auto&&... children) {
    return Element<ui::Caption>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Colgroup(auto&&... children) {
    return Element<ui::Colgroup>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Col(auto&&... children) {
    return Element<ui::Col>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Thead(auto&&... children) {
    return Element<ui::Thead>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Tbody(auto&&... children) {
    return Element<ui::Tbody>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Tfoot(auto&&... children) {
    return Element<ui::Tfoot>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Tr(auto&&... children) {
    return Element<ui::Tr>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Th(auto&&... children) {
    return Element<ui::Th>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Td(auto&&... children) {
    return Element<ui::Td>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Form(auto&&... children) {
    return Element<ui::Form>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Fieldset(auto&&... children) {
    return Element<ui::Fieldset>(semanticChild(std::forward<decltype(children)>(children))...);
  }
  inline auto Legend() { return Element<ui::Legend>(); }
  inline auto Legend(std::string_view text) { return Legend().text(text); }
  inline auto Output() { return Element<ui::Output>(); }
  inline auto Output(std::string_view text) { return Output().text(text); }
  inline auto Meter() { return Element<ui::Meter>(); }

  inline auto Div(auto&&... children) {
    return Element<ui::Div>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Span(auto&&... children) {
    return Element<ui::Span>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Address(auto&&... children) {
    return Element<ui::Address>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Article(auto&&... children) {
    return Element<ui::Article>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Aside(auto&&... children) {
    return Element<ui::Aside>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Footer(auto&&... children) {
    return Element<ui::Footer>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Header(auto&&... children) {
    return Element<ui::Header>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Hgroup(auto&&... children) {
    return Element<ui::Hgroup>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Main(auto&&... children) {
    return Element<ui::Main>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Nav(auto&&... children) {
    return Element<ui::Nav>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Section(auto&&... children) {
    return Element<ui::Section>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Search(auto&&... children) {
    return Element<ui::Search>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Figure(auto&&... children) {
    return Element<ui::Figure>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Figcaption(auto&&... children) {
    return Element<ui::Figcaption>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Window(auto&&... children) {
    return Element<ui::Window>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Body(auto&&... children) {
    return Element<ui::Body>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Ul(auto&&... children) {
    return Element<ui::Ul>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Ol(auto&&... children) {
    return Element<ui::Ol>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Li(auto&&... children) {
    return Element<ui::Li>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto ListMenu(auto&&... children) {
    return Element<ui::ListMenu>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Dl(auto&&... children) {
    return Element<ui::Dl>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Dt(auto&&... children) {
    return Element<ui::Dt>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto Dd(auto&&... children) {
    return Element<ui::Dd>(semanticChild(std::forward<decltype(children)>(children))...);
  }

  inline auto H1() { return Element<ui::H1>(); }
  inline auto H1(std::string_view text) { return H1().text(text); }

  inline auto H2() { return Element<ui::H2>(); }
  inline auto H2(std::string_view text) { return H2().text(text); }

  inline auto H3() { return Element<ui::H3>(); }
  inline auto H3(std::string_view text) { return H3().text(text); }

  inline auto H4() { return Element<ui::H4>(); }
  inline auto H4(std::string_view text) { return H4().text(text); }

  inline auto H5() { return Element<ui::H5>(); }
  inline auto H5(std::string_view text) { return H5().text(text); }

  inline auto H6() { return Element<ui::H6>(); }
  inline auto H6(std::string_view text) { return H6().text(text); }

  inline auto P() { return Element<ui::P>(); }
  inline auto P(std::string_view text) { return P().text(text); }

  inline auto Pre() { return Element<ui::Pre>(); }
  inline auto Pre(std::string_view text) { return Pre().text(text); }

  inline auto Blockquote() { return Element<ui::Blockquote>(); }
  inline auto Blockquote(std::string_view text) { return Blockquote().text(text); }

  inline auto Br() { return Element<ui::Br>(); }
  inline auto Hr() { return Element<ui::Hr>(); }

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

  /// Wrap a single control with a text-only hint.
  inline auto WithTooltip(Description owner, std::string_view text) {
    return Tooltip(std::move(owner), TooltipContent(Label(text)));
  }

  /// Describe a button without installing a text property.
  inline auto Button() {
    return Element<ui::Button>();
  }

  /// Describe a button with managed text.
  inline auto Button(std::string_view text) {
    return Element<ui::Button>().text(text);
  }

  /// Describe a native CheckBox.
  inline auto CheckBox() {
    return Element<ui::CheckBox>();
  }

  /// Describe a CheckBox with a managed caption.
  inline auto CheckBox(std::string_view text) {
    return CheckBox().text(text);
  }

  /// Describe a native RadioButton.
  inline auto RadioButton() {
    return Element<ui::RadioButton>();
  }

  /// Describe a RadioButton with a managed caption.
  inline auto RadioButton(std::string_view text) {
    return RadioButton().text(text);
  }

  /// Describe a native Switch.
  inline auto Switch() {
    return Element<ui::Switch>();
  }

  /// Describe a Switch with a managed caption.
  inline auto Switch(std::string_view text) {
    return Switch().text(text);
  }

  /// Describe a single-line text field.
  inline auto TextInput() {
    return Element<ui::TextInput>();
  }

  inline auto Option(std::string_view text = {}) { return ui::Option(std::string(text)); }
  inline auto Optgroup(auto&&... entries) {
    return ui::Optgroup(std::vector<ui::Option>{std::forward<decltype(entries)>(entries)...});
  }

  inline auto TextInput(ui::Datalist suggestions) {
    return TextInput().suggestions(std::move(suggestions));
  }
  inline auto Datalist(auto&&... entries) {
    return ui::Datalist(std::vector<ui::Option>{std::forward<decltype(entries)>(entries)...});
  }

  /// Describe a multiline editor.
  inline auto TextArea() {
    return Element<ui::TextArea>();
  }

  /// Describe a fixed track for the enclosing scrollable panel.
  inline auto ScrollBar() {
    return Element<ui::ScrollBar>();
  }

  /// Describe a shared raster image.
  inline auto Image() {
    return Element<ui::Image>();
  }

  inline auto Source() { return ui::Source(); }
  inline auto Picture() { return Element<ui::Picture>(); }
  template<class... S> requires(sizeof...(S)>0 && (std::same_as<std::remove_cvref_t<S>,ui::Source>&&...))
  auto Picture(S&&... entries) { return Picture().sources(Sources{std::forward<S>(entries)...}); }

  /// Describe a custom drawing leaf.
  inline auto Canvas() {
    return Element<ui::Canvas>();
  }

  /// Describe a native Slider.
  inline auto Slider() {
    return Element<ui::Slider>();
  }

  /// Describe a native SpinBox.
  inline auto SpinBox() {
    return Element<ui::SpinBox>();
  }

  /// Describe a native Select.
  inline auto Select() {
    return Element<ui::Select>();
  }

  inline auto FileInput() { return Element<ui::FileInput>(); }

  /// Describe a native ColorPicker.
  inline auto ColorPicker() {
    return Element<ui::ColorPicker>();
  }

  /// Describe a native DatePicker.
  inline auto DatePicker() {
    return Element<ui::DatePicker>();
  }

  /// Describe a native ComboBox.
  inline auto ComboBox() {
    return Element<ui::ComboBox>();
  }

  template<class... Entries> requires (sizeof...(Entries) > 0 && (std::constructible_from<Choice, Entries> && ...))
  auto Select(Entries&&... entries) { return Select().options(Choices{std::forward<Entries>(entries)...}); }
  template<class... Entries> requires (sizeof...(Entries) > 0 && (std::constructible_from<Choice, Entries> && ...))
  auto ComboBox(Entries&&... entries) { return ComboBox().options(Choices{std::forward<Entries>(entries)...}); }

  /// Describe a native ProgressBar.
  inline auto ProgressBar() {
    return Element<ui::ProgressBar>();
  }

  /// Describe a layout separator. The zero-argument overload is a menu item.
  inline auto Separator(Orientation axis) {
    return Element<ui::Separator>().orientation(axis);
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
            if (property->id() == typeid(PropertyId<&ui::Popup::setOpen>)) {
              continue;
            }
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
          if (!next.scoped_) {
            next.scoped_ = previous.scoped_.value_or(std::vector<std::string>{});
          }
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
            auto detached = panel.remove(element);
            old.reset();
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
          for (auto& uri : next.globals_) {
            context.attachStyleSheet(uri);
          }
          if (!slot || !slot->matches(next)) {
            if (slot) {
              if (parent) {
                auto detached = parent->remove(slot->actual());
                slot.reset();
              } else {
                context.setRoot(nullptr);
                slot.reset();
              }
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
          if (next.scoped_ != slot->previous.scoped_) {
            if (next.scoped_) {
              slot->widget->setStyleScope(*next.scoped_);
            } else {
              slot->widget->clearStyleScope();
            }
          }
          slot->configure(next);
          if (!slot->children.empty() || !next.children_.empty()) {
            slot->reconcileChildren(context, std::move(next.children_));
          }
          slot->detachReference();
          if (next.reference_) {
            *next.reference_ = slot->widget;
          }
          for (auto& property : next.properties_) {
            if (property->id() == typeid(PropertyId<&ui::Popup::setOpen>)) {
              property->evaluate(slot->branch);
              property->apply(*slot->widget, false);
            }
          }
          if (next.afterChildren_) {
            next.afterChildren_(*slot->widget);
            next.afterChildren_ = {};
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
            context.setRoot(nullptr);
            root.reset();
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

#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
