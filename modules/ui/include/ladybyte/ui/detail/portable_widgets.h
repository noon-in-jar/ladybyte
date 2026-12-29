#pragma once
#include <ladybyte/ui/native_actions.h>
#include <ladybyte/ui/imperative_contract.h>
#include <ladybyte/ui/input.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/core/rich_text.h>
#include <ladybyte/ui/text_control_model.h>
#include <ladybyte/ui/range_model.h>
#include <ladybyte/ui/image_model.h>
#include <ladybyte/ui/picture_model.h>
#include <ladybyte/ui/toggle_model.h>
#include <ladybyte/ui/selection_model.h>
#include <ladybyte/ui/picker_values.h>
#include <ladybyte/ui/file_selection.h>
#include <ladybyte/ui/viewport.h>
#include <ladybyte/ui/document.h>
#include <ladybyte/ui/theme.h>

#include <optional>

namespace ladybyte::ui {
  class Context;
  class Element;
  class Slider;
  class Panel;
  namespace portable_detail {
    void applyDocumentHead(Context*);
    void dispatchWidgetEvent(int,int,double);
    int mountDeclarativeWidget(Element&);
    void placeDeclarativeWidget(Element&, Panel*, std::size_t);
    void observeSlider(Slider&, std::function<void(int, const ValueChanged&)>);
  }

  /// Portable implementation of the common imperative element contract.
  class Element : public detail::ElementModel<Element> {
      friend class Context;
      friend class Panel;
      friend int portable_detail::mountDeclarativeWidget(Element&);
      friend void portable_detail::placeDeclarativeWidget(Element&, Panel*, std::size_t);
    public:
      Element() : Element(Type::Element) {}
      ~Element() override;
      void setId(std::string) override;
      void setFormName(std::string) override;
      void setDataAttributes(DataAttributes) override;
      void setColumnSpan(int) override;
      void setHeaderScope(std::string) override;
      bool requestFormFocus();
      void setText(std::string) override;
      void setRichText(core::RichText);
      const auto& richText() const { return richText_; }
      void setClasses(std::vector<std::string>) override;
      void setBox(Box) override;
      void setDirection(std::optional<Direction>) override;
      void setLanguage(std::optional<std::string>) override;
      void setCss(std::string_view) override;
      void setVisible(bool) override;
      void setEnabled(bool) override;
      virtual bool checked() const { return false; }

    protected:
      void setDisclosureOpen(bool);
      explicit Element(Type type) : detail::ElementModel<Element>(type) {}
      virtual void attach(Context*);
      void mountBackend(Context*);
      void placeBackend(Panel*, std::size_t);
      bool effectivelyEnabled() const;
      virtual void detach() noexcept;
      virtual void configureLayout();
      virtual void parentChanged() {}
      void configure();
      Context* context_{};
      int handle_{};
      std::size_t placementIndex_{};

    private:
      std::string css_;
      std::optional<core::RichText> richText_;
  };

  /// Renderer-independent drawing callbacks; the host projects the recorded frame.
  class Canvas final : public Element {
    public:
      using Painter = std::function<void(graphics::Canvas&, Size)>;
      using Measure = std::function<Size(Size)>;
      Canvas() : Element(Type::Canvas) {}
      void setPainter(Painter);
      void setMeasure(Measure);
      void invalidatePaint();
      void invalidateLayout();
      Vec2 localToGlobal(Vec2 point) const { return point + origin_; }
      Vec2 globalToLocal(Vec2 point) const { return point - origin_; }
      bool capturePointer();
      void releasePointer();
      /// Internal adapter hooks; callbacks run synchronously on the UI thread.
      Size measureCanvas(Size available) const;
      graphics::DisplayList recordCanvas(Size size, Vec2 origin);
      void inputCanvas(const Input&, Vec2 origin);
    protected:
      void configureLayout() override;
    private:
      Painter painter_;
      Measure measure_;
      Vec2 origin_{};
  };

  class Panel : public Element, public detail::ChildOwner<Panel, Element> {
      friend class detail::ChildOwner<Panel, Element>;
      friend class RadioButton;
    public:
      explicit Panel(Orientation orientation = Orientation::Vertical, float spacing = 0);
      using detail::ChildOwner<Panel, Element>::add;
      Orientation orientation() const { return orientation_; }
      void setOrientation(Orientation);
      Element& add(std::unique_ptr<Element>&&);
      std::unique_ptr<Element> remove(Element&);
      void moveChild(Element&, std::size_t);
      std::vector<Element*> childElements() const;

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
      void setLabelFor(std::string);
      const std::string& labelFor() const { return labelFor_; }
      bool activateAssociation();
    protected:
      void configureLayout() override;
    private:
      std::string labelFor_;
  };

  class Button : public Label, public detail::ButtonEvents {
    public:
      explicit Button(std::string text) : Label(std::move(text)) {
        type_ = Type::Button;
      }
      void setRole(ButtonRole);
      ButtonRole role() const { return role_; }
      virtual void activateButton();
    protected:
      void configureLayout() override;
    private:
      ButtonRole role_ = ButtonRole::Action;
  };

  class FileInput final : public Button, public detail::FileSelectionModel {
    public:
      using ChangeEvent=FilesChanged;
      FileInput() : Button("Choose file") { type_=Type::FileInput; }
      void activateButton() override;
    protected:
      void configureLayout() override;
    private:
      friend void portable_detail::dispatchWidgetEvent(int,int,double);
      void receiveSelection(FileSelectionResult);
      void fileOptionsChanged() override;
      void fileSelectionChanged() override;
  };

  class Toolbar final : public Panel {
    public:
      Toolbar() : Panel(Orientation::Horizontal, toolbarSpacing) { type_ = Type::Toolbar; }
  };

  class Toggle : public Element, public detail::ToggleModel {
    public:
      using ChangeEvent = CheckedChanged;
      bool checked() const override { return detail::ToggleModel::checked(); }
      using detail::ToggleModel::setChecked;
    protected:
      Toggle(Type, std::string, bool);
      void configureLayout() override;
    private:
      friend bool portable_detail_dispatch_toggle(Element&);
      friend class Label;
      void checkedChanged() override;
      void receiveActivation();
  };

  class CheckBox final : public Toggle {
    public:
      explicit CheckBox(std::string text = {}, bool checked = false)
        : Toggle(Type::CheckBox, std::move(text), checked) {}
      /// Authored default is independent of live checkedness and silent.
      bool defaultChecked() const { return defaultChoice(); }
      void setDefaultChecked(bool value) { setDefaultChoice(value); }
      /// Independent mixed presentation; checkedness remains observable.
      bool indeterminate() const { return mixed(); }
      void setIndeterminate(bool value) { setMixed(value); }
  };

  class Switch final : public Toggle {
    public:
      explicit Switch(std::string text = {}, bool checked = false)
        : Toggle(Type::Switch, std::move(text), checked) {}
  };

  class RadioButton final : public Toggle, public detail::RadioGroupModel {
    public:
      explicit RadioButton(std::string text = {}, bool checked = false)
        : Toggle(Type::RadioButton, std::move(text), checked) {}
      /// Authored default is independent of live checkedness and silent.
      bool defaultChecked() const { return defaultChoice(); }
      void setDefaultChecked(bool value) { setDefaultChoice(value); }
    private:
      void parentChanged() override;
      void groupChanged() override;
      void excludePeers() override;
  };

  /// Portable single-choice dropdown, using the common selection model.
  class ComboBox : public Element, public detail::SelectionModel {
    public:
      using ChangeEvent = SelectionChanged;
      explicit ComboBox(std::vector<std::string> items = {})
        : ComboBox(Type::ComboBox, std::move(items)) {}
      bool isOpen() const;
    protected:
      ComboBox(Type, std::vector<std::string>);
      void configureLayout() override;
    private:
      friend bool portable_detail_dispatch_selection(Element&, double);
      void receiveSelection(double);
      void optionsChanging(const Choices&, int) override;
      void selectionChanging(int) override;
      int projectedHandle_{};
  };

  class Select final : public ComboBox {
    public:
      explicit Select(std::vector<std::string> items = {})
        : ComboBox(Type::Select, std::move(items)) {}
  };

  /// An exported image resource rendered by the selected backend.
  class Image : public Element, public detail::ImageModel {
    public:
      Image() : Image(Type::Image) {}
      const Sources& sources() const { return sources_; }
      void setSources(Sources);
    protected:
      explicit Image(Type type) : Element(type) {}
      void configureLayout() override;
      void detach() noexcept override;
    private:
      void refreshPicture(const std::string&, const ViewportMetrics&);
      Sources sources_;
      std::vector<std::string> candidates_;
      core::EventConnection viewportConnection_;
      void uriChanging(const std::string&) override;
      void altChanging(const std::string&) override;
      void fitChanging(ImageFit) override;
  };

  class Picture final : public Image {
    public:
      Picture() : Image(Type::Picture) {}
      explicit Picture(Sources sources) : Picture() { setSources(std::move(sources)); }
  };

  class RangeControl : public Element, public detail::RangeModel {
    protected:
      explicit RangeControl(Type type) : Element(type) {}
      void configureLayout() override;

    private:
      void rangeChanged(bool) override;
      void valueChanged() override;
  };

  class Slider final : public RangeControl {
    public:
      using ChangeEvent = ValueChanged;
      Slider() : RangeControl(Type::Slider) {}

    private:
      friend bool portable_detail_dispatch_range(Element&, int, double);
      friend void portable_detail::observeSlider(Slider&, std::function<void(int, const ValueChanged&)>);
      void receiveValue(int event, double value);
      // The Web-only onInput/onChange distinction is an adapter concern.
      std::function<void(int, const ValueChanged&)> declarativeEvent_;
  };

  class SpinBox final : public RangeControl {
    public:
      using ChangeEvent = ValueChanged;
      SpinBox() : RangeControl(Type::SpinBox) {}

    private:
      friend bool portable_detail_dispatch_spin(Element&, int, double);
      void receiveValue(int event, double candidate);
  };

  class Separator : public Element {
    public:
      explicit Separator(Orientation axis = Orientation::Horizontal)
        : Element(Type::Separator), orientation_(axis) {}
      Orientation orientation() const { return orientation_; }
      void setOrientation(Orientation);

    protected:
      void configureLayout() override;

    private:
      Orientation orientation_;
  };

  class ProgressBar final : public RangeControl {
    public:
      ProgressBar() : RangeControl(Type::ProgressBar) {}
      bool indeterminate() const { return indeterminate_; }
      void setIndeterminate(bool);
    protected:
      void configureLayout() override;
    private:
      bool indeterminate_{};
  };

  /// Civil date picker backed by the platform calendar.
  class DatePicker final : public Element {
    public:
      using Date = std::chrono::year_month_day;
      using ChangeEvent = DateChanged;
      static constexpr Date defaultValue{std::chrono::year{1970}, std::chrono::January, std::chrono::day{1}};
      explicit DatePicker(Date value = defaultValue) : Element(Type::DatePicker) { setValue(value); }
      Date value() const { return value_; }
      void setValue(Date);
    protected:
      void configureLayout() override;
    private:
      Date value_ = defaultValue;
  };

  /// sRGB color picker backed by the platform color chooser.
  class ColorPicker final : public Element {
    public:
      using ChangeEvent = ColorChanged;
      static constexpr Color defaultValue{};
      explicit ColorPicker(Color value = defaultValue) : Element(Type::ColorPicker) { setValue(value); }
      Color value() const { return value_; }
      void setValue(Color);
    protected:
      void configureLayout() override;
    private:
      Color value_ = defaultValue;
  };

  class TextInput : public Element, public detail::TextControlModel {
    public:
      TextInput() : TextInput(Type::TextInput) {}
      void setValue(std::string) override;
      void setSuggestions(Datalist);
      const std::string& value() const override { return value_; }
      void select(std::size_t anchor, std::size_t caret) override;
      void setPlaceholder(std::string) override;
      void setReadOnly(bool) override;
      bool editable() const override;
      void setPassword(bool) override;
      void setInputKind(InputKind) override;

    protected:
      explicit TextInput(Type type) : Element(type), detail::TextControlModel(type == Type::TextArea) {}
      void configureLayout() override;
      void updateTextOptions();
      void requiredChanged() override;
      void validityChanged() const override;
      std::weak_ptr<void> validationLifetime() const override { return const_cast<TextInput*>(this)->lifetime(); }
      std::size_t graphemeCount() const override;

    private:
      void receiveEdit();
      void receiveSuggestion(double);
      void projectSuggestions();
      int projectedSuggestions_{};
      void receiveSubmit();
      friend bool portable_detail_dispatch_text(Element&, int);
      friend bool portable_detail_dispatch_suggestion(Element&, double);
      std::string normalize(std::string) const;
      std::string value_;
      std::optional<std::pair<std::size_t,std::size_t>> selection_;
  };

  class TextArea final : public TextInput, public detail::TextAreaModel {
    public:
      TextArea() : TextInput(Type::TextArea) {}
      void setWrap(bool value) override;
      void setAcceptTab(bool value) override;
      void setAcceptEnter(bool value) override;
  };

  /// Owns the imperative root mounted by the platform adapter.
  /// The portable backend supports one active root at a time.
  class Context : public detail::RootOwner<Context, Element> {
      friend class detail::RootOwner<Context, Element>;
      friend class Panel;
    public:
      Context();
      ~Context();
      /// Native back/close/quit requests and explicit confirmed exit.
      NativeActions nativeActions;
      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;
      /// Default inherited direction. Explicit widget direction and CSS may override it.
      void setDirection(Direction);
      Direction direction() const { return direction_; }
      /// Default content language of the logical document. Empty means unknown.
      void setLanguage(std::string);
      const std::string& language() const { return language_; }

      void setRoot(std::unique_ptr<Element>);
      Element* rootElement() const noexcept { return root_.get(); }
      void setHead(document::Head);
      const document::Head& head() const { return head_; }
      std::function<void(const std::optional<std::string>&)> onDocumentTitle;
      void setTheme(std::shared_ptr<const Theme>);
      template <class T> requires std::derived_from<std::remove_cvref_t<T>, Theme>
      void setTheme(T&& theme) { setTheme(std::make_shared<std::remove_cvref_t<T>>(std::forward<T>(theme))); }
      void resetTheme() { setTheme(std::shared_ptr<const Theme>{}); }
      const std::shared_ptr<const Theme>& activeTheme() const { return activeTheme_; }
      /// The portable adapters have one host viewport; all reads are reactive.
      ViewportMetrics viewportMetrics() const;
      Size viewport() const { return viewportMetrics().contentSize(); }
      core::EventDispatcher& viewportEvents();
      /// Flush reactive content owned by this Context.
      void update();

    private:
      friend void portable_detail::applyDocumentHead(Context*);
      void checkMutation() const;
      document::Head head_;
      Direction direction_ = Direction::LeftToRight;
      std::string language_;
      std::unique_ptr<Element> root_;
      std::shared_ptr<const Theme> activeTheme_;
  };
}  // namespace ladybyte::ui
