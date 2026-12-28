#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/theme.h>
#include <ladybyte/ui/semantic.h>
#include <ladybyte/ui/form.h>
#include <ladybyte/ui/dialog.h>
#include <ladybyte/ui/text_control_model.h>
#include <ladybyte/ui/image_model.h>
#include <ladybyte/ui/declarative/state.h>

#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <typeindex>

namespace ladybyte::ui {
  class Separator;
  class Context;
  namespace declarative {
    using ui::ImageFit;
    using ui::Input;
    using ui::PointerDown;
    using ui::PointerMove;
    using ui::PointerUp;
    using ui::Placement;
    using ui::PlacementAlignment;
    template<std::derived_from<ui::Element> T>
    class ElementRef {
      template<Type> friend struct Builder;
      std::shared_ptr<ui::Element*> slot_=std::make_shared<ui::Element*>(nullptr);
    public:
      T* get() const { return dynamic_cast<T*>(*slot_); }
    };
    struct Description {
        using Render = std::function<Description()>;
        using Sheets = std::vector<std::string>;
        std::optional<Type> kind;
        std::type_index type;
        std::source_location location;
        std::optional<std::string> identity;
        std::function<Render()> instantiate;
        std::vector<Description> children;
        Sheets globals;
        std::optional<Sheets> scoped;
        std::string publicId, accessible, classesValue, declarations, uri, alternative, radioGroup;
        std::string formNameValue, labelTarget, headerScopeValue;
        ui::DataAttributes dataAttributesValue;
        int columnSpanValue = 1;
        ButtonRole buttonRole = ButtonRole::Action;
        Box layout;
        std::optional<Direction> presentationDirection;
        std::optional<std::string> contentLanguage;
        std::shared_ptr<ui::Element*> referenceSlot;
        std::function<bool()> readOpen;
        std::vector<std::function<void(const Opened&)>> opened;
        std::vector<std::function<void(const Closed&)>> closed;
        ui::Portal::Anchor overlayAnchor;
        Rect overlayRect{};
        Vec2 overlayOffset{};
        Placement overlayPlacement=Placement::Absolute;
        PlacementAlignment overlayAlignment=PlacementAlignment::Start;
        std::vector<Placement> overlayFallbacks;
        std::string overlayDestination;
        int overlayPriority{};
        float overlayPadding{};
        bool overlayFlip=true, overlayShift=true, overlayMatchWidth{}, overlayMatchHeight{}, overlayFit{};
        bool overlayModal{}, overlayEscape=true, overlayOutside{}, overlayForward{}, overlayFocus{};
        bool overlayInteractive=true, overlayPassThrough{}, overlayRestore{}, overlayDefer{};
        ui::Portal::Presentation overlayPresentation;
        Range bounds;
        Orientation separatorAxis = Orientation::Horizontal;
        Orientation panelAxis = Orientation::Vertical;
        Sources pictureSources;
        ImageFit imageFit = ImageFit::Contain;
        std::function<std::string()> readText;
        std::function<core::RichText()> readRichText;
        std::function<bool()> readVisible, readEnabled, readChecked, readDefaultChecked, readIndeterminate, readDisclosureOpen;
        std::vector<std::function<void(const DisclosureChanged&)>> disclosureChanges;
        std::function<int()> readSelection;
        Choices choices;
        ui::Datalist suggestionList;
        std::function<double()> readValue;
        std::function<std::string()> readStringValue;
        std::function<ui::Color()> readColor;
        std::function<std::chrono::year_month_day()> readDate;
        std::vector<std::function<void(const ColorChanged&)>> colorChanges;
        std::vector<std::function<void(const DateChanged&)>> dateChanges;
        ui::Canvas::Painter canvasPaint;
        ui::Canvas::Measure canvasMeasure;
        std::vector<std::function<void(const PointerDown&)>> pointerDown;
        std::vector<std::function<void(const PointerMove&)>> pointerMove;
        std::vector<std::function<void(const PointerUp&)>> pointerUp;
        std::vector<std::function<void(const Input&)>> canvasInputs;
        std::string fileAccept;
        bool fileMultiple{};
        std::vector<std::function<void(const FilesChanged&)>> fileChanges;
        std::vector<std::function<void(const FileSelectionCancelled&)>> fileCancels;
        std::vector<std::function<void(const FileSelectionFailed&)>> fileErrors;
        std::string placeholderText;
        bool textReadOnly{}, textPassword{}, textWrap{}, textAcceptTab{}, textAcceptEnter{true};
        std::size_t textLimit{};
        ui::InputKind textKind = ui::InputKind::Text;
        bool textRequired{};
        ui::detail::TextControlModel::Validator textValidator;
        std::vector<std::function<void(const TextChanged&)>> textChanges;
        std::vector<std::function<void(const Submitted&)>> submissions;
        std::function<void(const Clicked&)> click;
        std::vector<std::function<void(const FormSubmitted&)>> formSubmissions;
        std::vector<std::function<void(const FormInvalid&)>> formInvalid;
        std::vector<std::function<void(const FormReset&)>> formResets;
        std::vector<std::function<void(const LinkActivated&)>> linkActivations;
        std::function<void(const ValueChanged&)> change, input;
        std::vector<std::function<void(const ValueChanged&)>> spinChanges;
        std::vector<std::function<void(const CheckedChanged&)>> checkedChanges;
        std::vector<std::function<void(const SelectionChanged&)>> selectionChanges;

        Description(std::optional<Type> kind, std::type_index type)
          : kind(kind),
            type(type) {
        }

        void styles(const Sheets& global, const Sheets& local) {
          globals.insert(globals.end(), global.begin(), global.end());
          if (!scoped) {
            scoped = local;
          }
        }
    };

    template <Type K>
    struct Builder : Description {
        static constexpr bool numeric = K == Type::Slider || K == Type::ProgressBar || K == Type::SpinBox || K == Type::Meter;
        static constexpr bool toggle = K == Type::CheckBox || K == Type::RadioButton || K == Type::Switch;
        static constexpr bool choice = K == Type::ComboBox || K == Type::Select;
        static constexpr bool textual = K == Type::Label || K == Type::Button || K == Type::Summary || toggle || isSemanticText(K);
        static constexpr bool editor = K == Type::TextInput || K == Type::TextArea;

        Builder()
          : Description(K, typeid(Builder)) {
          if constexpr (K == Type::Toolbar || K == Type::Span) panelAxis = Orientation::Horizontal;
          if constexpr (K == Type::Meter) bounds = {0, 1, 1};
          if constexpr (K==Type::Dialog || K==Type::Popup) {
            overlayPlacement=K==Type::Dialog ? Placement::Center : Placement::Bottom;
            overlayOutside=K==Type::Popup;
            overlayFocus=K==Type::Dialog;
            overlayRestore=true;
          }
        }

        Builder&& key(std::string value,
          std::source_location source = std::source_location::current()) && {
          location = source;
          identity = std::move(value);
          return std::move(*this);
        }

        Builder&& key(std::integral auto value,
          std::source_location source = std::source_location::current()) && {
          return std::move(*this).key(std::to_string(value), source);
        }

        Builder&& accessibleName(std::string value) && {
          accessible = std::move(value);
          return std::move(*this);
        }

        Builder&& columnSpan(int value) && requires(isTableCell(K) || isTableMetadata(K)) {
          ui::detail::validateTableSpan(value);
          columnSpanValue = value;
          return std::move(*this);
        }
        Builder&& headerScope(std::string value) && requires(K == Type::Th) {
          if (!ui::detail::validHeaderScope(value)) throw std::invalid_argument("Invalid table header scope");
          headerScopeValue = std::move(value);
          return std::move(*this);
        }
        Builder&& formName(std::string value) && {
          formNameValue = std::move(value);
          return std::move(*this);
        }
        Builder&& labelFor(std::string value) && requires(K == Type::Label) {
          labelTarget = std::move(value);
          return std::move(*this);
        }
        Builder&& role(ButtonRole value) && requires(K == Type::Button) {
          buttonRole = value;
          return std::move(*this);
        }
        Builder&& id(std::string value) && {
          publicId = std::move(value);
          return std::move(*this);
        }

        Builder&& dataAttributes(ui::DataAttributes value) && {
          dataAttributesValue=ui::detail::normalizeDataAttributes(std::move(value));
          return std::move(*this);
        }
        Builder&& classes(std::string_view value) && {
          classesValue = value;
          return std::move(*this);
        }

        Builder&& addClass(std::string_view value) && {
          if (!classesValue.empty()) {
            classesValue += ' ';
          }
          classesValue += value;
          return std::move(*this);
        }

        template<class T>
        Builder&& ref(const ElementRef<T>& value) && { referenceSlot=value.slot_; return std::move(*this); }
        template<class T>
        Builder&& anchor(ElementRef<T> value) && requires(isOverlayType(K)) {
          overlayAnchor=[value]{return value.get();}; return std::move(*this);
        }
        Builder&& open(bool value) && requires(K==Type::Popup || K==Type::Dialog) {
          readOpen=[value]{return value;}; return std::move(*this);
        }
        Builder&& bindOpen(State<bool> value) && requires(K==Type::Popup || K==Type::Dialog) {
          readOpen=[value]{return value.get();};
          opened.emplace_back([value](const Opened&){value.set(true);});
          closed.emplace_back([value](const Closed&){value.set(false);});
          return std::move(*this);
        }
        Builder&& onOpen(auto callback) && requires(K==Type::Popup || K==Type::Dialog) {
          opened.emplace_back([callback=std::move(callback)](const Opened& e) mutable {
            if constexpr (std::invocable<decltype(callback),const Opened&>) callback(e); else callback();
          }); return std::move(*this);
        }
        Builder&& onClose(auto callback) && requires(K==Type::Popup || K==Type::Dialog) {
          closed.emplace_back([callback=std::move(callback)](const Closed& e) mutable {
            if constexpr (std::invocable<decltype(callback),const Closed&>) callback(e); else callback();
          }); return std::move(*this);
        }
        Builder&& modal(bool value) && requires(K==Type::Dialog) { overlayModal=value;return std::move(*this); }
        Builder&& placement(Placement value) && requires(isOverlayType(K)) { overlayPlacement=std::move(value); return std::move(*this); }
        Builder&& alignment(PlacementAlignment value) && requires(isOverlayType(K)) { overlayAlignment=std::move(value); return std::move(*this); }
        Builder&& anchorRect(Rect value) && requires(isOverlayType(K)) { overlayRect=std::move(value); return std::move(*this); }
        Builder&& offset(Vec2 value) && requires(isOverlayType(K)) { overlayOffset=std::move(value); return std::move(*this); }
        Builder&& viewportPadding(float value) && requires(isOverlayType(K)) { overlayPadding=std::move(value); return std::move(*this); }
        Builder&& fallbacks(std::vector<Placement> value) && requires(isOverlayType(K)) { overlayFallbacks=std::move(value); return std::move(*this); }
        Builder&& flip(bool value) && requires(isOverlayType(K)) { overlayFlip=std::move(value); return std::move(*this); }
        Builder&& shift(bool value) && requires(isOverlayType(K)) { overlayShift=std::move(value); return std::move(*this); }
        Builder&& matchWidth(bool value) && requires(isOverlayType(K)) { overlayMatchWidth=std::move(value); return std::move(*this); }
        Builder&& matchHeight(bool value) && requires(isOverlayType(K)) { overlayMatchHeight=std::move(value); return std::move(*this); }
        Builder&& fitAvailable(bool value) && requires(isOverlayType(K)) { overlayFit=std::move(value); return std::move(*this); }
        Builder&& destination(std::string value) && requires(isOverlayType(K)) { overlayDestination=std::move(value); return std::move(*this); }
        Builder&& priority(int value) && requires(isOverlayType(K)) { overlayPriority=std::move(value); return std::move(*this); }
        Builder&& interactive(bool value) && requires(isOverlayType(K)) { overlayInteractive=std::move(value); return std::move(*this); }
        Builder&& passThrough(bool value) && requires(isOverlayType(K)) { overlayPassThrough=std::move(value); return std::move(*this); }
        Builder&& restoreFocus(bool value) && requires(isOverlayType(K)) { overlayRestore=std::move(value); return std::move(*this); }
        Builder&& dismissOnEscape(bool value) && requires(isOverlayType(K)) { overlayEscape=std::move(value); return std::move(*this); }
        Builder&& dismissOnOutsideClick(bool value) && requires(isOverlayType(K)) { overlayOutside=std::move(value); return std::move(*this); }
        Builder&& forwardOutsidePress(bool value) && requires(isOverlayType(K)) { overlayForward=std::move(value); return std::move(*this); }
        Builder&& focusOnOpen(bool value) && requires(isOverlayType(K)) { overlayFocus=std::move(value); return std::move(*this); }
        Builder&& deferExit(bool value) && requires(isOverlayType(K)) { overlayDefer=std::move(value); return std::move(*this); }
        Builder&& presentation(ui::Portal::Presentation value) && requires(isOverlayType(K)) { overlayPresentation=std::move(value); return std::move(*this); }
        Builder&& direction(std::optional<Direction> value) && {
          presentationDirection = value;
          return std::move(*this);
        }

        Builder&& lang(std::optional<std::string> value) && {
          contentLanguage = std::move(value);
          return std::move(*this);
        }

        Builder&& css(std::string_view value) && {
          declarations = value;
          return std::move(*this);
        }

        Builder&& box(Box value) && {
          layout = value;
          return std::move(*this);
        }

        Builder&& expand() && {
          layout.expand = true;
          return std::move(*this);
        }

        Builder&& visible(bool value) && {
          readVisible = [value] {
            return value;
          };
          return std::move(*this);
        }

        Builder&& enabled(bool value) && {
          readEnabled = [value] {
            return value;
          };
          return std::move(*this);
        }

        Builder&& onToggle(auto callback) && requires(K==Type::Details) {
          disclosureChanges.emplace_back(std::move(callback));return std::move(*this);
        }
        Builder&& open(bool value) && requires(K==Type::Details) {
          readDisclosureOpen=[value]{return value;};return std::move(*this);
        }
        Builder&& bindOpen(State<bool> value) && requires(K==Type::Details) {
          disclosureChanges.emplace_back([value](const DisclosureChanged& e){value.set(e.open);});
          readDisclosureOpen=[value]{return value.get();};return std::move(*this);
        }
        Builder&& bindVisible(State<bool> value) && {
          readVisible = [value] {
            return value.get();
          };
          return std::move(*this);
        }

        Builder&& bindEnabled(State<bool> value) && {
          readEnabled = [value] {
            return value.get();
          };
          return std::move(*this);
        }

        Builder&& text(std::string_view value) &&
          requires textual
        {
          readRichText = {};
          readText = [s = std::string(value)] {
            return s;
          };
          return std::move(*this);
        }

        Builder&& richText(core::RichText value) && requires (K == Type::Label || isSemanticText(K)) {
          readText = {};
          readRichText = [value = std::move(value)] { return value; };
          return std::move(*this);
        }

        template <std::invocable F>
        Builder&& bindText(F read) &&
          requires textual
        {
          readRichText = {};
          readText = [read] {
            return std::string(read());
          };
          return std::move(*this);
        }

        template <class T>
        Builder&& bindText(State<T> value, auto format) &&
          requires textual
        {
          return std::move(*this).bindText([value, format] {
            return format(value.get());
          });
        }

        template <class T>
        Builder&& bindText(State<T> value) &&
          requires textual
        {
          return std::move(*this).bindText(value, [](const T& v) {
            if constexpr (std::constructible_from<std::string, const T&>) {
              return std::string(v);
            } else {
              return std::to_string(v);
            }
          });
        }

        Builder&& checked(bool value) && requires toggle {
          readChecked = [value] { return value; };
          return std::move(*this);
        }

        Builder&& bindChecked(State<bool> value) && requires toggle {
          readChecked = [value] { return value.get(); };
          return std::move(*this);
        }

        Builder&& defaultChecked(bool value) && requires(K == Type::CheckBox || K == Type::RadioButton) {
          readDefaultChecked=[value]{return value;};return std::move(*this);
        }
        Builder&& bindDefaultChecked(State<bool> value) && requires(K == Type::CheckBox || K == Type::RadioButton) {
          readDefaultChecked=[value]{return value.get();};return std::move(*this);
        }

        Builder&& indeterminate(bool value) && requires(K == Type::CheckBox || K == Type::ProgressBar) {
          readIndeterminate=[value]{return value;};return std::move(*this);
        }
        Builder&& bindIndeterminate(State<bool> value) && requires(K == Type::CheckBox || K == Type::ProgressBar) {
          readIndeterminate=[value]{return value.get();};return std::move(*this);
        }

        Builder&& group(std::string value) && requires(K == Type::RadioButton) {
          radioGroup = std::move(value);
          return std::move(*this);
        }

        Builder&& onChange(auto callback) && requires toggle {
          checkedChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& items(std::vector<std::string> labels) && requires choice {
          choices.clear();
          for (auto& label : labels) choices.emplace_back(ui::Option(std::move(label)));
          return std::move(*this);
        }

        Builder&& options(Choices entries) && requires choice {
          choices = std::move(entries);
          return std::move(*this);
        }

        Builder&& suggestions(ui::Datalist entries) && requires(K == Type::TextInput) {
          suggestionList = std::move(entries);
          return std::move(*this);
        }

        Builder&& selectedIndex(int index) && requires choice {
          readSelection = [index] { return index; };
          return std::move(*this);
        }

        Builder&& bindSelectedIndex(State<int> index) && requires choice {
          readSelection = [index] { return index.get(); };
          return std::move(*this);
        }

        Builder&& onChange(auto callback) && requires choice {
          selectionChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& range(Range value) &&
          requires numeric
        {
          bounds = value;
          return std::move(*this);
        }

        Builder&& value(double value) &&
          requires numeric
        {
          readValue = [value] {
            return value;
          };
          return std::move(*this);
        }

        template <class T>
        Builder&& bindValue(State<T> value) &&
          requires numeric
        {
          readValue = [value] {
            return double(value.get());
          };
          return std::move(*this);
        }

        Builder&& value(ui::Color value) && requires(K == Type::ColorPicker) {
          readColor = [value] { return value; };
          return std::move(*this);
        }
        Builder&& value(std::chrono::year_month_day value) && requires(K == Type::DatePicker) {
          readDate = [value] { return value; };
          return std::move(*this);
        }
        Builder&& bindValue(State<ui::Color> value) && requires(K == Type::ColorPicker) {
          readColor = [value] { return value.get(); };
          return std::move(*this);
        }
        Builder&& bindValue(State<std::chrono::year_month_day> value) && requires(K == Type::DatePicker) {
          readDate = [value] { return value.get(); };
          return std::move(*this);
        }
        Builder&& onPaint(ui::Canvas::Painter value) && requires(K == Type::Canvas) {
          canvasPaint=std::move(value); return std::move(*this);
        }
        Builder&& onMeasure(ui::Canvas::Measure value) && requires(K == Type::Canvas) {
          canvasMeasure=std::move(value); return std::move(*this);
        }
        Builder&& accept(std::string value) && requires(K == Type::FileInput) {
          ui::detail::validateAccept(value); fileAccept=std::move(value); return std::move(*this);
        }
        Builder&& multiple(bool value) && requires(K == Type::FileInput) {
          fileMultiple=value; return std::move(*this);
        }
        Builder&& onChange(auto callback) && requires(K == Type::FileInput) {
          fileChanges.emplace_back(std::move(callback)); return std::move(*this);
        }
        Builder&& onCancel(auto callback) && requires(K == Type::FileInput) {
          fileCancels.emplace_back(std::move(callback)); return std::move(*this);
        }
        Builder&& onError(auto callback) && requires(K == Type::FileInput) {
          fileErrors.emplace_back(std::move(callback)); return std::move(*this);
        }
        Builder&& onChange(auto callback) && requires(K == Type::ColorPicker) {
          colorChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }
        Builder&& onChange(auto callback) && requires(K == Type::DatePicker) {
          dateChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& value(std::string value) && requires editor {
          if (readStringValue) throw std::invalid_argument("Duplicate text value binding");
          readStringValue = [value = std::move(value)] { return value; };
          return std::move(*this);
        }

        Builder&& bindValue(State<std::string> value) && requires editor {
          if (readStringValue) throw std::invalid_argument("Duplicate text value binding");
          auto [read, write] = detail::textValueBinding(std::move(value));
          readStringValue = std::move(read);
          textChanges.emplace_back(std::move(write));
          return std::move(*this);
        }

        Builder&& placeholder(std::string value) && requires editor {
          placeholderText = std::move(value);
          return std::move(*this);
        }

        Builder&& readOnly(bool value) && requires editor {
          textReadOnly = value;
          return std::move(*this);
        }

        Builder&& password(bool value) && requires editor {
          textPassword = value;
          return std::move(*this);
        }

        Builder&& maxLength(std::size_t value) && requires editor {
          textLimit = value;
          return std::move(*this);
        }

        Builder&& inputKind(ui::InputKind kind) && requires editor {
          textKind = kind;
          return std::move(*this);
        }

        Builder&& required(bool value = true) && requires editor {
          textRequired = value;
          return std::move(*this);
        }

        Builder&& validator(ui::detail::TextControlModel::Validator value) && requires editor {
          textValidator = std::move(value);
          return std::move(*this);
        }

        Builder&& wrap(bool value) && requires(K == Type::TextArea) {
          textWrap = value;
          return std::move(*this);
        }

        Builder&& acceptTab(bool value) && requires(K == Type::TextArea) {
          textAcceptTab = value;
          return std::move(*this);
        }

        Builder&& acceptEnter(bool value) && requires(K == Type::TextArea) {
          textAcceptEnter = value;
          return std::move(*this);
        }

        Builder&& onChange(auto callback) && requires editor {
          textChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& onSubmit(auto callback) && requires(K == Type::Form) {
          formSubmissions.emplace_back(std::move(callback));
          return std::move(*this);
        }
        Builder&& onReset(auto callback) && requires(K == Type::Form) {
          formResets.emplace_back(std::move(callback));
          return std::move(*this);
        }
        Builder&& onSubmit(auto callback) && requires editor {
          submissions.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& source(std::string value) &&
          requires(K == Type::Image || K == Type::Picture)
        {
          ui::detail::validateImageUri(value);
          uri = std::move(value);
          return std::move(*this);
        }

        template <std::convertible_to<std::string_view> S>
        Builder&& source(S&& value) &&
          requires(K == Type::Image || K == Type::Picture)
        {
          if constexpr (std::is_pointer_v<std::remove_reference_t<S>>) {
            if (!value) throw std::invalid_argument("Null image URI");
          }
          return std::move(*this).source(std::string(std::string_view(std::forward<S>(value))));
        }

        Builder&& sources(Sources value) && requires(K == Type::Picture) {
          ui::detail::validatePictureSources(value);
          pictureSources=std::move(value); return std::move(*this);
        }
        Builder&& src(std::string value) && requires(K == Type::Image || K == Type::Picture) {
          return std::move(*this).source(std::move(value));
        }
        Builder&& fit(ImageFit value) &&
          requires(K == Type::Image || K == Type::Picture)
        {
          imageFit = value;
          return std::move(*this);
        }

        Builder&& alt(std::string value) &&
          requires(K == Type::Image || K == Type::Picture)
        {
          alternative = std::move(value);
          return std::move(*this);
        }

        Builder&& onClick(auto callback) &&
          requires(K == Type::Button || K == Type::Summary)
        {
          if constexpr (std::invocable<decltype(callback)&, const Clicked&>) {
            click = std::move(callback);
          } else {
            auto action = std::function<void()>(std::move(callback));
            click = {};
            if (action) click = [fn = std::move(action)](const Clicked&) { fn(); };
          }
          return std::move(*this);
        }

        Builder&& onLinkActivated(auto callback) &&
          requires(K == Type::Label || isSemanticText(K))
        {
          linkActivations.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& onChange(auto callback) &&
          requires(K == Type::Slider)
        {
          change = std::move(callback);
          return std::move(*this);
        }

        Builder&& onChange(auto callback) && requires(K == Type::SpinBox) {
          spinChanges.emplace_back(std::move(callback));
          return std::move(*this);
        }

        Builder&& orientation(Orientation axis) && requires(isPanelType(K)) {
          panelAxis = axis;
          return std::move(*this);
        }

        Builder&& orientation(Orientation axis) && requires(K == Type::Separator) {
          separatorAxis = axis;
          return std::move(*this);
        }

        Builder&& onInput(auto callback) &&
          requires(K == Type::Slider)
        {
          input = std::move(callback);
          return std::move(*this);
        }

        template <class Event>
        Builder&& on(auto callback) && {
          if constexpr (K==Type::Canvas && std::same_as<Event,PointerDown>) {
            pointerDown.emplace_back(std::move(callback)); return std::move(*this);
          } else if constexpr (K==Type::Canvas && std::same_as<Event,PointerMove>) {
            pointerMove.emplace_back(std::move(callback)); return std::move(*this);
          } else if constexpr (K==Type::Canvas && std::same_as<Event,PointerUp>) {
            pointerUp.emplace_back(std::move(callback)); return std::move(*this);
          } else if constexpr (K==Type::Canvas && std::same_as<Event,Input>) {
            canvasInputs.emplace_back(std::move(callback)); return std::move(*this);
          } else if constexpr (K==Type::Details && std::same_as<Event,DisclosureChanged>) {
            return std::move(*this).onToggle(std::move(callback));
          } else if constexpr (std::same_as<Event, Opened> && (K==Type::Popup || K==Type::Dialog)) {
            return std::move(*this).onOpen(std::move(callback));
          } else if constexpr (std::same_as<Event, Closed> && (K==Type::Popup || K==Type::Dialog)) {
            return std::move(*this).onClose(std::move(callback));
          } else if constexpr (std::same_as<Event, Clicked>) {
            return std::move(*this).onClick(std::move(callback));
          } else if constexpr (std::same_as<Event, LinkActivated>) {
            return std::move(*this).onLinkActivated(std::move(callback));
          } else if constexpr (K == Type::Form && std::same_as<Event, FormSubmitted>) {
            return std::move(*this).onSubmit(std::move(callback));
          } else if constexpr (K == Type::Form && std::same_as<Event, FormReset>) {
            return std::move(*this).onReset(std::move(callback));
          } else if constexpr (K == Type::Form && std::same_as<Event, FormInvalid>) {
            formInvalid.emplace_back(std::move(callback));
            return std::move(*this);
          } else if constexpr (std::same_as<Event, Submitted> && editor) {
            return std::move(*this).onSubmit(std::move(callback));
          } else {
            static_assert(std::same_as<Event, ValueChanged> || (std::same_as<Event, TextChanged> && editor)
              || (std::same_as<Event, CheckedChanged> && toggle)
              || (std::same_as<Event, SelectionChanged> && choice),
              "Unsupported portable UI event");
            return std::move(*this).onChange(std::move(callback));
          }
        }
    };

    template <class C>
    struct Component : Description {
        explicit Component(auto... args)
          : Description(std::nullopt, typeid(C)) {
          instantiate = [... args = std::move(args)] {
            return [instance = std::make_shared<C>(args...)]() -> Description {
              return instance->render();
            };
          };
        }

        Component&& key(std::string value,
          std::source_location source = std::source_location::current()) && {
          location = source;
          identity = std::move(value);
          return std::move(*this);
        }

        Component&& key(std::integral auto value,
          std::source_location source = std::source_location::current()) && {
          return std::move(*this).key(std::to_string(value), source);
        }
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

    inline auto Panel(auto&&... children) {
      Builder<Type::Panel> result;
      result.children = Fragment(std::forward<decltype(children)>(children)...);
      return result;
    }

    inline auto semanticChild(auto&& child) {
      if constexpr (std::convertible_to<decltype(child), std::string_view>)
        return Builder<Type::Label>().text(std::string_view(child));
      else
        return std::forward<decltype(child)>(child);
    }

    template <Type K, class... Children> requires (isSemanticContainer(K))
    auto semantic(Children&&... children) {
      Builder<K> result;
      if constexpr(K == Type::Tr) result.panelAxis=Orientation::Horizontal;
      result.children = Fragment(semanticChild(std::forward<Children>(children))...);
      return result;
    }

    inline auto Details(auto&&... children) { return semantic<Type::Details>(std::forward<decltype(children)>(children)...); }
    inline auto Summary(std::string_view text={}) { return Builder<Type::Summary>().text(text); }
    inline auto Portal(auto&&... children) {
      Builder<Type::Portal> r; r.children=Fragment(std::forward<decltype(children)>(children)...); return r;
    }
    inline auto Popup(auto&&... children) {
      Builder<Type::Popup> r; r.children=Fragment(std::forward<decltype(children)>(children)...); return r;
    }
    inline auto Popover(auto&&... children) { return Popup(std::forward<decltype(children)>(children)...); }
    inline auto Dialog(auto&&... children) {
      Builder<Type::Dialog> r; r.children=Fragment(std::forward<decltype(children)>(children)...); return r;
    }
    inline auto Table(auto&&... children) {
      return semantic<Type::Table>(std::forward<decltype(children)>(children)...);
    }
    inline auto Caption(auto&&... children) {
      return semantic<Type::Caption>(std::forward<decltype(children)>(children)...);
    }
    inline auto Colgroup(auto&&... children) {
      return semantic<Type::Colgroup>(std::forward<decltype(children)>(children)...);
    }
    inline auto Col(auto&&... children) {
      return semantic<Type::Col>(std::forward<decltype(children)>(children)...);
    }
    inline auto Thead(auto&&... children) {
      return semantic<Type::Thead>(std::forward<decltype(children)>(children)...);
    }
    inline auto Tbody(auto&&... children) {
      return semantic<Type::Tbody>(std::forward<decltype(children)>(children)...);
    }
    inline auto Tfoot(auto&&... children) {
      return semantic<Type::Tfoot>(std::forward<decltype(children)>(children)...);
    }
    inline auto Tr(auto&&... children) {
      return semantic<Type::Tr>(std::forward<decltype(children)>(children)...);
    }
    inline auto Th(auto&&... children) {
      return semantic<Type::Th>(std::forward<decltype(children)>(children)...);
    }
    inline auto Td(auto&&... children) {
      return semantic<Type::Td>(std::forward<decltype(children)>(children)...);
    }
    inline auto Form(auto&&... children) {
      return semantic<Type::Form>(std::forward<decltype(children)>(children)...);
    }
    inline auto Fieldset(auto&&... children) {
      return semantic<Type::Fieldset>(std::forward<decltype(children)>(children)...);
    }
    inline auto Legend() { return Builder<Type::Legend>(); }
    inline auto Legend(std::string_view value) { return Legend().text(value); }
    inline auto Output() { return Builder<Type::Output>(); }
    inline auto Output(std::string_view value) { return Output().text(value); }
    inline auto Meter() { return Builder<Type::Meter>(); }

    inline auto Div(auto&&... children) {
      return semantic<Type::Div>(std::forward<decltype(children)>(children)...);
    }

    inline auto Span(auto&&... children) {
      return semantic<Type::Span>(std::forward<decltype(children)>(children)...);
    }

    inline auto Address(auto&&... children) {
      return semantic<Type::Address>(std::forward<decltype(children)>(children)...);
    }

    inline auto Article(auto&&... children) {
      return semantic<Type::Article>(std::forward<decltype(children)>(children)...);
    }

    inline auto Aside(auto&&... children) {
      return semantic<Type::Aside>(std::forward<decltype(children)>(children)...);
    }

    inline auto Footer(auto&&... children) {
      return semantic<Type::Footer>(std::forward<decltype(children)>(children)...);
    }

    inline auto Header(auto&&... children) {
      return semantic<Type::Header>(std::forward<decltype(children)>(children)...);
    }

    inline auto Hgroup(auto&&... children) {
      return semantic<Type::Hgroup>(std::forward<decltype(children)>(children)...);
    }

    inline auto Main(auto&&... children) {
      return semantic<Type::Main>(std::forward<decltype(children)>(children)...);
    }

    inline auto Nav(auto&&... children) {
      return semantic<Type::Nav>(std::forward<decltype(children)>(children)...);
    }

    inline auto Section(auto&&... children) {
      return semantic<Type::Section>(std::forward<decltype(children)>(children)...);
    }

    inline auto Search(auto&&... children) {
      return semantic<Type::Search>(std::forward<decltype(children)>(children)...);
    }

    inline auto Figure(auto&&... children) {
      return semantic<Type::Figure>(std::forward<decltype(children)>(children)...);
    }

    inline auto Figcaption(auto&&... children) {
      return semantic<Type::Figcaption>(std::forward<decltype(children)>(children)...);
    }

    inline auto Window(auto&&... children) {
      return semantic<Type::Window>(std::forward<decltype(children)>(children)...);
    }

    inline auto Body(auto&&... children) {
      return semantic<Type::Body>(std::forward<decltype(children)>(children)...);
    }

    inline auto Ul(auto&&... children) {
      return semantic<Type::Ul>(std::forward<decltype(children)>(children)...);
    }

    inline auto Ol(auto&&... children) {
      return semantic<Type::Ol>(std::forward<decltype(children)>(children)...);
    }

    inline auto Li(auto&&... children) {
      return semantic<Type::Li>(std::forward<decltype(children)>(children)...);
    }

    inline auto ListMenu(auto&&... children) {
      return semantic<Type::ListMenu>(std::forward<decltype(children)>(children)...);
    }

    inline auto Dl(auto&&... children) {
      return semantic<Type::Dl>(std::forward<decltype(children)>(children)...);
    }

    inline auto Dt(auto&&... children) {
      return semantic<Type::Dt>(std::forward<decltype(children)>(children)...);
    }

    inline auto Dd(auto&&... children) {
      return semantic<Type::Dd>(std::forward<decltype(children)>(children)...);
    }

    inline auto H1(std::string_view text = {}) { return Builder<Type::H1>().text(text); }
    inline auto H2(std::string_view text = {}) { return Builder<Type::H2>().text(text); }
    inline auto H3(std::string_view text = {}) { return Builder<Type::H3>().text(text); }
    inline auto H4(std::string_view text = {}) { return Builder<Type::H4>().text(text); }
    inline auto H5(std::string_view text = {}) { return Builder<Type::H5>().text(text); }
    inline auto H6(std::string_view text = {}) { return Builder<Type::H6>().text(text); }
    inline auto P(std::string_view text = {}) { return Builder<Type::P>().text(text); }
    inline auto Pre(std::string_view text = {}) { return Builder<Type::Pre>().text(text); }
    inline auto Blockquote(std::string_view text = {}) { return Builder<Type::Blockquote>().text(text); }
    inline auto Br() { return Builder<Type::Br>(); }
    inline auto Hr() { return Builder<Type::Hr>(); }

    inline auto Toolbar(auto&&... children) {
      Builder<Type::Toolbar> result;
      result.children = Fragment(std::forward<decltype(children)>(children)...);
      return result;
    }

    inline auto Label(std::string_view text = {}) {
      return Builder<Type::Label>().text(text);
    }

    inline auto Button(std::string_view text = {}) {
      return Builder<Type::Button>().text(text);
    }

    inline auto CheckBox(std::string_view text = {}) {
      return Builder<Type::CheckBox>().text(text);
    }

    inline auto RadioButton(std::string_view text = {}) {
      return Builder<Type::RadioButton>().text(text);
    }

    inline auto Switch(std::string_view text = {}) {
      return Builder<Type::Switch>().text(text);
    }

    inline auto ComboBox() { return Builder<Type::ComboBox>(); }
    inline auto Select() { return Builder<Type::Select>(); }

    inline auto TextInput() { return Builder<Type::TextInput>(); }
    inline auto Canvas() { return Builder<Type::Canvas>(); }
    inline auto FileInput() { return Builder<Type::FileInput>(); }
    inline auto ColorPicker() { return Builder<Type::ColorPicker>(); }
    inline auto DatePicker() { return Builder<Type::DatePicker>(); }
    inline auto TextInput(ui::Datalist suggestions) { return TextInput().suggestions(std::move(suggestions)); }
    inline auto Datalist(auto&&... entries) {
      return ui::Datalist(std::vector<ui::Option>{std::forward<decltype(entries)>(entries)...});
    }
    inline auto Option(std::string_view text = {}) { return ui::Option(std::string(text)); }
    inline auto Optgroup(auto&&... entries) {
      return ui::Optgroup(std::vector<ui::Option>{std::forward<decltype(entries)>(entries)...});
    }
    template<class... Entries> requires (sizeof...(Entries) > 0 && (std::constructible_from<Choice, Entries> && ...))
    auto Select(Entries&&... entries) { return Select().options(Choices{std::forward<Entries>(entries)...}); }
    template<class... Entries> requires (sizeof...(Entries) > 0 && (std::constructible_from<Choice, Entries> && ...))
    auto ComboBox(Entries&&... entries) { return ComboBox().options(Choices{std::forward<Entries>(entries)...}); }

    inline auto TextArea() { return Builder<Type::TextArea>(); }

    inline auto Slider() {
      return Builder<Type::Slider>();
    }

    inline auto SpinBox() { return Builder<Type::SpinBox>(); }

    // The LBX Ladybyte profile already emits this typed factory for layout
    // separators (the native no-argument Separator() denotes a menu entry).
    template<class T> requires std::same_as<T, ui::Separator>
    auto Element() { return Builder<Type::Separator>(); }

    inline auto Separator(Orientation axis) {
      return Builder<Type::Separator>().orientation(axis);
    }

    inline auto ProgressBar() {
      return Builder<Type::ProgressBar>();
    }

    inline auto Source() { return ui::Source(); }
    inline auto Picture() { return Builder<Type::Picture>(); }
    template<class... S> requires(sizeof...(S)>0 && (std::same_as<std::remove_cvref_t<S>,ui::Source>&&...))
    auto Picture(S&&... entries) { return Picture().sources(Sources{std::forward<S>(entries)...}); }

    inline auto Image() {
      return Builder<Type::Image>();
    }

    void setContent(Description root);
    void setContent(Description root, std::shared_ptr<const Theme> theme);
    /// Context-bound content shares desktop ownership syntax. The current
    /// portable backend supports only one active root.
    void setContent(ui::Context&, Description root);
    void unmount();
    void unmount(ui::Context&);
    void update();

    template <class C, class... Args>
    void mount(ui::Context& context, Args&&... args) {
      setContent(context, Component<C>(std::forward<Args>(args)...));
    }

    template <class C>
    void mount(auto&&... args) {
      setContent(Component<C>(std::forward<decltype(args)>(args)...));
    }
  }  // namespace declarative
}  // namespace ladybyte::ui
