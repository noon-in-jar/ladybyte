#include <ladybyte/ui.h>
#include "bridge.h"

#include <cmath>
#include <sstream>
#include <locale>
#include <unordered_map>

namespace ladybyte::ui {
  namespace {
    using portable_detail::apply;
    Context* activeContext{};
    std::unordered_map<int, Element*> liveWidgets;
    // Close retained popup sessions when their logical ancestors become hidden.
    // Snapshot handles and re-resolve them after arbitrary close callbacks.
    void dismissSuppressedDescendants(Element* root) {
      std::vector<int> descendants;
      for(const auto& [id,e]:liveWidgets) {
        auto* popup=dynamic_cast<Popup*>(e);
        if(!popup || !popup->isOpen() || e->effectivelyVisible()) continue;
        for(auto* p=e->parent();p;p=p->parent())
          if(p==root){descendants.push_back(id);break;}
      }
      for(auto id:descendants) {
        auto it=liveWidgets.find(id);
        if(it!=liveWidgets.end())
          if(auto* popup=dynamic_cast<Popup*>(it->second);popup && !popup->effectivelyVisible())
            popup->dismiss(DismissReason::ParentClosed);
      }
    }


    std::string classString(const std::vector<std::string>& values) {
      std::string result;
      for (const auto& value : values) {
        if (!result.empty()) result += ' ';
        result += value;
      }
      return result;
    }

    void projectRich(int handle, const core::RichText& rich) {
      auto visit = [&](auto&& self, const std::vector<core::RichText::Node>& nodes) -> void {
        for (const auto& node : nodes) {
          if (node.tag == core::InlineTag::Text) apply(handle, "richText", node.text);
          else {
            apply(handle, "richOpen", std::string(core::inlineTagName(node.tag)));
            for (const auto& [name, value] : node.attributes) apply(handle, "richAttr", name + "\n" + value);
            self(self, node.children);
            apply(handle, "richClose");
          }
        }
      };
      apply(handle, "richBegin");
      visit(visit, rich.nodes());
      apply(handle, "richCommit");
    }

    void resetRoot() noexcept {
      try { apply(0, "reset"); } catch (...) {}
    }
  }

  Element::~Element() { detach(); }

  void Canvas::setPainter(Painter value) {
    painter_ = std::move(value);
    invalidatePaint();
  }
  void Canvas::setMeasure(Measure value) {
    measure_ = std::move(value);
    invalidateLayout();
  }
  void Canvas::invalidatePaint() { if (handle_) apply(handle_, "canvasInvalidate"); }
  void Canvas::invalidateLayout() { if (handle_) apply(handle_, "canvasLayout"); }
  bool Canvas::capturePointer() { return handle_ && portable_detail::captureCanvasPointer(handle_); }
  void Canvas::releasePointer() { if (handle_) apply(handle_, "canvasRelease"); }
  void Canvas::configureLayout() { invalidateLayout(); }
  Size Canvas::measureCanvas(Size available) const {
    auto measure = measure_; // preserve callable if user replaces it during invocation
    auto size = measure ? measure(available) : Size{};
    if (!std::isfinite(size.width) || !std::isfinite(size.height)
        || size.width < 0 || size.height < 0)
      throw std::invalid_argument("Invalid Canvas intrinsic size");
    return size;
  }
  graphics::DisplayList Canvas::recordCanvas(Size size, Vec2 origin) {
    origin_ = origin;
    auto painter = painter_;
    graphics::DisplayList list;
    if (painter && size.width > 0 && size.height > 0) {
      graphics::Canvas recorder(list);
      painter(recorder, size);
    }
    return list;
  }
  void Canvas::inputCanvas(const Input& e, Vec2 origin) {
    origin_ = origin;
    if (e.action == Action::Down) events.publish(PointerDown{e});
    else if (e.action == Action::Move) events.publish(PointerMove{e});
    else if (e.action == Action::Up) events.publish(PointerUp{e});
    else events.publish(e);
  }
  namespace portable_detail {
    static Canvas* findCanvas(int id) {
      auto it = liveWidgets.find(id);
      return it == liveWidgets.end() ? nullptr : dynamic_cast<Canvas*>(it->second);
    }
    Size canvasMeasure(int id, Size available) {
      if (auto* canvas = findCanvas(id)) return canvas->measureCanvas(available);
      return {};
    }
    graphics::DisplayList canvasRecord(int id, Size size, Vec2 origin) {
      if (auto* canvas = findCanvas(id)) return canvas->recordCanvas(size, origin);
      return {};
    }
    void canvasInput(int id, const Input& event, Vec2 origin) {
      if (!interactive(id) && event.action != Action::Cancel && event.action != Action::Blur) return;
      if (auto* canvas = findCanvas(id)) canvas->inputCanvas(event,origin);
    }
  }

  void Element::setId(std::string value) {
    if (handle_) apply(handle_, "id", value);
    id_ = std::move(value);
  }

  void Element::setDataAttributes(DataAttributes value) {
    auto next=detail::normalizeDataAttributes(std::move(value));
    if(next==dataAttributes_)return;
    if(handle_)apply(handle_,"dataAttributes",detail::encodeDataAttributes(next));
    dataAttributes_=std::move(next);
  }
  void Element::setFormName(std::string name) {
    if (handle_) apply(handle_, "formName", name);
    formName_ = std::move(name);
  }
  void Element::setColumnSpan(int value) {
    const auto previous=columnSpan_;
    detail::ElementModel<Element>::setColumnSpan(value);
    if (handle_ && value!=previous) apply(handle_, "columnSpan", {}, value);
  }
  void Element::setHeaderScope(std::string value) {
    const auto previous=headerScope_;
    detail::ElementModel<Element>::setHeaderScope(std::move(value));
    if (handle_ && previous!=headerScope_) apply(handle_, "headerScope", headerScope_);
  }
  void Element::setDisclosureOpen(bool value) {
    if(type_!=Type::Details) throw std::invalid_argument("Expected Details");
    if(disclosureOpen_==value) return;
    disclosureOpen_=value;
    if(handle_) apply(handle_,"disclosureOpen",{},value);
    if(!value) dismissSuppressedDescendants(this);
  }
  bool Element::requestFormFocus() {
    if (!handle_ || !effectivelyEnabled() || !detail::formVisible(*this)) return false;
    apply(handle_, "formFocus");
    return true;
  }
  void Label::setLabelFor(std::string target) {
    labelFor_ = std::move(target);
    if (handle_) configureLayout();
  }
  void Label::configureLayout() {
    if (type_ == Type::Label) apply(handle_, "labelFor", labelFor_);
  }
  bool Label::activateAssociation() {
    auto* target = detail::associatedElement(*this);
    if (!target) return false;
    auto focused = target->requestFormFocus();
    if (auto* button = dynamic_cast<Button*>(target)) button->activateButton();
    else if (auto* toggle = dynamic_cast<Toggle*>(target)) toggle->receiveActivation();
    return focused;
  }
  void Button::setRole(ButtonRole role) {
    role_ = role;
    if (handle_) configureLayout();
  }
  void FileInput::configureLayout() {
    apply(handle_,"fileAccept",accept());
    apply(handle_,"fileMultiple",{},multiple());
  }
  void FileInput::fileOptionsChanged() { if (handle_) configureLayout(); fileSelectionChanged(); }
  void FileInput::fileSelectionChanged() {
    setText(files_.empty() ? (multiple() ? "Choose files" : "Choose file")
      : files_.size()==1 ? files_.front().metadata().name : std::to_string(files_.size())+" files selected");
    if (handle_ && files_.empty()) apply(handle_,"fileClear");
  }
  void FileInput::activateButton() {
    if (!handle_ || !effectivelyEnabled() || !detail::formVisible(*this) || choosing()) return;
    beginSelection(); apply(handle_,"fileChoose");
  }
  void FileInput::receiveSelection(FileSelectionResult result) {
    if (applySelection(result)) events.publish(FilesChanged(files_));
    else if (!result) events.publish(FileSelectionFailed(result.error()));
    else events.publish(FileSelectionCancelled{});
  }
  void Button::configureLayout() { apply(handle_, "buttonRole", {}, int(role_)); }
  std::vector<Element*> Panel::childElements() const {
    std::vector<Element*> result;
    if (!children_.empty()) {
      for (const auto& child : children_) result.push_back(child.get());
    } else {
      for (auto [id, element] : liveWidgets) {
        if (element->parent() == this) result.push_back(element);
      }
      std::ranges::sort(result, {}, &Element::placementIndex_);
    }
    return result;
  }

  void Portal::project() {
    if (!handle_) return;
    auto* popup = dynamic_cast<Popup*>(this);
    std::ostringstream data;
    data.imbue(std::locale::classic());
    data << int(placement_) << ' ' << int(alignment_) << ' ' << offset_.x << ' ' << offset_.y << ' '
      << padding_ << ' ' << rect_.x << ' ' << rect_.y << ' ' << rect_.width << ' ' << rect_.height << ' '
      << anchorHandle_ << ' ' << flip_ << ' ' << shift_ << ' ' << matchWidth_ << ' ' << matchHeight_ << ' ' << fit_ << ' '
      << passThrough_ << ' ' << interactive_ << ' ' << restoreFocus_ << ' ' << priority_ << ' ' << modal() << ' '
      << (popup && popup->dismissOnOutsideClick()) << ' ' << (popup && popup->dismissOnEscape()) << ' '
      << (popup && popup->forwardsOutsidePress()) << ' ' << (popup && popup->focusesOnOpen());
    for (auto fallback : fallbacks_) data << ' ' << int(fallback);
    apply(handle_,"overlayOptions",data.str());
  }
  void Portal::configureLayout() { Panel::configureLayout(); project(); }
  void Portal::setVisible(bool value) {
    if (visible_ == value) return;
    Element::setVisible(value);
  }
  void Portal::setDestination(std::string value) {
    if (!value.empty()) throw std::invalid_argument("Named portal destinations require SDL");
  }
  void Portal::setPriority(int value) { priority_=value; project(); }
  void Portal::bringToFront() { if (handle_) apply(handle_,"overlayRaise"); }
  void Portal::setInteractive(bool value) { interactive_=value; project(); }
  void Portal::setAlignment(PlacementAlignment value) { alignment_=value; project(); }
  void Portal::setOffset(Vec2 value) {
    if (!std::isfinite(value.x)||!std::isfinite(value.y)) throw std::invalid_argument("Invalid overlay offset");
    offset_=value; project();
  }
  void Portal::setViewportPadding(float value) {
    if (!std::isfinite(value)||value<0) throw std::invalid_argument("Invalid viewport padding");
    padding_=value; project();
  }
  void Portal::setFallbacks(std::vector<Placement> value) { fallbacks_=std::move(value); project(); }
  void Portal::setFlip(bool value) { flip_=value; project(); }
  void Portal::setShift(bool value) { shift_=value; project(); }
  void Portal::setMatchWidth(bool value) { matchWidth_=value; project(); }
  void Portal::setMatchHeight(bool value) { matchHeight_=value; project(); }
  void Portal::setFitAvailable(bool value) { fit_=value; project(); }
  void Portal::setPlacement(Placement value) { placement_=value; project(); }
  void Portal::setAnchorRect(Rect value) {
    if (!std::isfinite(value.x)||!std::isfinite(value.y)||!std::isfinite(value.width)||!std::isfinite(value.height)||value.width<0||value.height<0)
      throw std::invalid_argument("Invalid overlay anchor rectangle");
    rect_=value; project();
  }
  void Portal::setAnchor(Anchor value) { anchor_=std::move(value); if (!anchor_) {anchorHandle_=0;project();} else if(context_) portable_detail::refreshOverlayAnchors(); }
  void Portal::setPassThrough(bool value) { passThrough_=value; project(); }
  void Portal::setRestoreFocus(bool value) { restoreFocus_=value; project(); }
  void Popup::setOpen(bool value) {
    if (!value) { dismiss(DismissReason::Programmatic); return; }
    if (visible_ || dismissing_) return;
    opening(); project(); Portal::setVisible(true);
    if (visible_) events.publish(Opened{});
  }
  void Popup::dismiss(DismissReason why) {
    if (!visible_ || dismissing_) return;
    dismissing_=true; auto alive=lifetime();
    try { Portal::setVisible(false); }
    catch (...) { if(!alive.expired()) dismissing_=false; throw; }
    if (alive.expired()) return;
    dismissing_=false; events.publish(Closed{why});
  }

  void Element::setText(std::string value) {
    if (handle_) apply(handle_, "text", value);
    richText_.reset();
    text_ = std::move(value);
  }

  void Element::setRichText(core::RichText value) {
    if (type_ != Type::Label && !isSemanticText(type_))
      throw std::invalid_argument("Rich text requires a Label or semantic text block");
    if (value.nodes().empty()) { setText({}); return; }
    auto validate = [&](auto&& self, const std::vector<core::RichText::Node>& nodes) -> void {
      for (const auto& node : nodes) {
        if (auto css = node.attribute("style"); !css.empty()) apply(0, "validateRichCss", std::string(css));
        self(self, node.children);
      }
    };
    validate(validate, value.nodes());
    auto plain = value.plain(); // validate before making a transaction
    if (richText_ && *richText_ == value) return;
    if (handle_) projectRich(handle_, value);
    richText_ = std::move(value);
    text_ = std::move(plain);
  }

  void Element::setClasses(std::vector<std::string> value) {
    if (handle_) apply(handle_, "classes", classString(value));
    classes_ = std::move(value);
  }

  void Element::setBox(Box value) {
    validateBox(value);
    box_ = value;
    if (handle_) configure();
  }

  namespace {
    std::string directionName(std::optional<Direction> value) {
      if (!value) return {};
      return *value == Direction::RightToLeft ? "rtl" : "ltr";
    }
  }

  void Element::setDirection(std::optional<Direction> value) {
    if (direction_ == value) return;
    if (handle_) apply(handle_, "direction", directionName(value));
    direction_ = value;
  }

  void Element::setLanguage(std::optional<std::string> value) {
    if (language_ == value) return;
    if (handle_) apply(handle_, "language", value.value_or(""), value.has_value());
    language_ = std::move(value);
  }

  void Element::setCss(std::string_view value) {
    // Validate before storing, including detached widgets.
    apply(0, "validateCss", std::string(value));
    css_ = value;
    if (handle_) configure();
  }

  void Element::setVisible(bool value) {
    if (handle_) apply(handle_, "visible", {}, value);
    const bool changed=visible_!=value;
    visible_ = value;
    if(changed&&!value) dismissSuppressedDescendants(this);
  }

  void Element::setEnabled(bool value) {
    if (handle_) apply(handle_, "enabled", {}, value);
    enabled_ = value;
  }

  void Element::configure() {
    apply(handle_, "css", css_);
    apply(handle_, "direction", directionName(direction_));
    apply(handle_, "expand", {}, box_.expand);
    apply(handle_, "align", {}, int(box_.align));
    apply(handle_, "minWidth", {}, box_.limits.min.width);
    apply(handle_, "minHeight", {}, box_.limits.min.height);
    apply(handle_, "maxWidth", {}, box_.limits.max.width);
    apply(handle_, "maxHeight", {}, box_.limits.max.height);
    apply(handle_, "marginTop", {}, box_.margin.top);
    apply(handle_, "marginRight", {}, box_.margin.right);
    apply(handle_, "marginBottom", {}, box_.margin.bottom);
    apply(handle_, "marginLeft", {}, box_.margin.left);
    configureLayout();
  }

  void Element::configureLayout() {}

  void Element::attach(Context* context) {
    if (!context) throw std::invalid_argument("Expected owning Context");
    mountBackend(context);
  }

  bool Element::effectivelyEnabled() const {
    for (auto* p = this; p; p = p->parent_) if (!p->enabled_ || !p->locallyVisible()) return false;
    return true;
  }

  void Element::mountBackend(Context* context) {
    if (context_ || handle_) throw std::invalid_argument("Expected detached widget");
    const int id = portable_detail::createWidget(type_);
    handle_ = id;
    context_ = context;
    try {
      liveWidgets.emplace(id, this);
      apply(id, "id", id_);
      if(language_)apply(id, "language", *language_, 1);
      if(!dataAttributes_.empty())apply(id,"dataAttributes",detail::encodeDataAttributes(dataAttributes_));
      if (!formName_.empty()) apply(id, "formName", formName_);
      if (isTableCell(type_) || isTableMetadata(type_)) apply(id,"columnSpan",{},columnSpan_);
      if(type_==Type::Details) apply(id,"disclosureOpen",{},disclosureOpen_);
      if (type_ == Type::Th && !headerScope_.empty()) apply(id,"headerScope",headerScope_);
      if (richText_) projectRich(id, *richText_);
      else apply(id, "text", text_);
      apply(id, "classes", classString(classes_));
      apply(id, "visible", {}, visible_);
      apply(id, "enabled", {}, enabled_);
      configure();
    } catch (...) {
      // Only remove this node; a Panel may also have detached children.
      Element::detach();
      throw;
    }
  }

  void Element::placeBackend(Panel* parent, std::size_t index) {
    if (!handle_ || (parent && !parent->handle_))
      throw std::logic_error("Expected mounted backend widgets");
    if (parent ? !allowsChild(parent->type_, type_, index) : requiresDocumentParent(type_))
      throw std::invalid_argument("Invalid semantic parent/child relationship");
    if (parent) detail::checkFormNesting(*parent, *this);
    apply(handle_, "place", std::to_string(parent ? parent->handle_ : 0), index);
    const bool changed = parent_ != parent;
    parent_ = parent;
    placementIndex_ = index;
    if (changed) parentChanged();
  }

  void Element::detach() noexcept {
    if (handle_) {
      liveWidgets.erase(handle_);
      portable_detail::removeWidget(handle_);
      handle_ = 0;
    }
    context_ = nullptr;
  }

  Toggle::Toggle(Type type, std::string text, bool checked)
    : Element(type), detail::ToggleModel(checked) { setText(std::move(text)); }

  void Toggle::configureLayout() {
    if(auto* radio=dynamic_cast<RadioButton*>(this))apply(handle_,"radioGroup",radio->group());
    apply(handle_, "checked", {}, checked());
    if(auto* check=dynamic_cast<CheckBox*>(this)) {
      apply(handle_,"defaultChecked",{},check->defaultChecked());
      apply(handle_,"indeterminate",{},mixed());
    }
    if(auto* radio=dynamic_cast<RadioButton*>(this))apply(handle_,"defaultChecked",{},radio->defaultChecked());
  }

  void Toggle::checkedChanged() {
    if (handle_) configureLayout();
  }

  void Toggle::receiveActivation() {
    if (effectivelyEnabled() && activate(type_ == Type::RadioButton))
      events.publish(CheckedChanged(checked()));
  }

  bool portable_detail_dispatch_toggle(Element& element) {
    auto* toggle = dynamic_cast<Toggle*>(&element);
    if (!toggle) return false;
    toggle->receiveActivation();
    return true;
  }

  void RadioButton::parentChanged() { if (checked()) excludePeers(); }
  void RadioButton::groupChanged() { if (checked()) excludePeers(); if(handle_)configureLayout(); }
  void RadioButton::excludePeers() {
    auto* panel = dynamic_cast<Panel*>(parent_);
    if (!panel) return;
    if (!panel->children_.empty()) {
      // Imperative panels also own detached children.
      for (auto& child : panel->children_)
        excludePeer(*this, dynamic_cast<RadioButton*>(child.get()));
    } else {
      // Declarative children are owned by the reconciler and share the same
      // logical parent link, including transparent components.
      for (auto [id, element] : liveWidgets) {
        if (element->parent() == panel)
          excludePeer(*this, dynamic_cast<RadioButton*>(element));
      }
    }
  }

  ComboBox::ComboBox(Type type, std::vector<std::string> items) : Element(type) {
    setItems(std::move(items));
  }

  bool ComboBox::isOpen() const { return handle_ && portable_detail::selectOpen(handle_); }

  void ComboBox::optionsChanging(const Choices& next, int selected) {
    if (!handle_) return;
    apply(handle_, "optionsBegin");
    auto option = [&](const Option& entry) {
      apply(handle_, "option", entry.text, entry.inactive);
      if (entry.valueText) apply(handle_, "optionValue", *entry.valueText);
    };
    for (auto& entry : next) {
      if (auto* item = std::get_if<Option>(&entry)) option(*item);
      else {
        const auto& group = std::get<Optgroup>(entry);
        apply(handle_, "optionsGroup", group.caption, group.inactive);
        for (auto& item : group.options) option(item);
        apply(handle_, "optionsGroupEnd");
      }
    }
    apply(handle_, "optionsCommit", {}, selected);
    projectedHandle_ = handle_;
  }

  void ComboBox::selectionChanging(int index) {
    if (handle_) apply(handle_, "selectedIndex", {}, index);
  }

  void ComboBox::configureLayout() {
    // Don't recreate options on CSS/box changes: preserve focus and popup.
    if (projectedHandle_ != handle_) optionsChanging(options(), selectedIndex());
  }

  void ComboBox::receiveSelection(double value) {
    if (!effectivelyEnabled() || !std::isfinite(value) || std::trunc(value) != value
      || value < 0 || value >= static_cast<double>(items().size())) {
      selectionChanging(selectedIndex());
      return;
    }
    if (!choiceRows().selectable(static_cast<int>(value))) {
      selectionChanging(selectedIndex());
      return;
    }
    if (acceptUserIndex(static_cast<int>(value))) events.publish(SelectionChanged(selectedIndex()));
  }

  bool portable_detail_dispatch_selection(Element& element, double value) {
    auto* choice = dynamic_cast<ComboBox*>(&element);
    if (!choice) return false;
    choice->receiveSelection(value);
    return true;
  }

  namespace { detail::ViewportState& hostViewport(); }

  void Image::uriChanging(const std::string& value) {
    if (!handle_) return;
    if(widgetType()==Type::Picture) {
      refreshPicture(value,hostViewport().get());
      return;
    }
    if (!value.empty() && !portable_detail::hasImage(value))
      throw std::invalid_argument("Unknown image " + value);
    apply(handle_, "source", value);
  }

  void Image::altChanging(const std::string& value) {
    if (handle_) apply(handle_, "alt", value);
  }

  void Image::fitChanging(ImageFit value) {
    if (handle_) apply(handle_, "imageFit", {}, int(value));
  }

  void Image::setSources(Sources value) {
    if(widgetType()!=Type::Picture)throw std::invalid_argument("Sources require Picture");
    detail::validatePictureSources(value);
    if(sources_==value)return;
    sources_=std::move(value);
    if(handle_)refreshPicture(sourceUri(),hostViewport().get());
  }

  void Image::refreshPicture(const std::string& fallback,const ViewportMetrics& view) {
    auto next=detail::pictureCandidates(sources_,fallback,view);
    if(next==candidates_)return;
#ifdef LB_UI_WEB
    // Canonical resource URIs cannot contain a newline. Browser decode errors
    // advance to the next candidate without introducing external URLs.
    std::string serialized;
    for(const auto& candidate:next)if(portable_detail::hasImage(candidate)) {
      if(!serialized.empty())serialized+='\n';
      serialized+=candidate;
    }
    apply(handle_,"pictureSources",serialized);
#else
    bool loaded=false;
    for(const auto& candidate:next)if(portable_detail::hasImage(candidate)) {
      try { apply(handle_,"source",candidate); loaded=true; break; }
      catch(const std::invalid_argument&) {} // native decode rejected this candidate
    }
    if(!loaded)apply(handle_,"source",{});
#endif
    candidates_=std::move(next);
  }
  void Image::detach() noexcept {
    viewportConnection_.disconnect();
    candidates_.clear();
    Element::detach();
  }
  void Image::configureLayout() {
    fitChanging(fit());
    altChanging(alt());
    if(widgetType()==Type::Picture && !viewportConnection_.isConnected()) {
      viewportConnection_=hostViewport().events().subscribe<ViewportChanged>(
        [this](const ViewportChanged& event){if(handle_)refreshPicture(sourceUri(),event.value);});
    }
    // The bridge deduplicates equal source URIs, including style updates.
    uriChanging(sourceUri());
  }

  void RangeControl::configureLayout() {
    const auto [minimum, maximum, step] = range();
    if (type_ == Type::Slider || type_ == Type::SpinBox || type_ == Type::Meter) {
      apply(handle_, "min", {}, minimum);
      apply(handle_, "max", {}, maximum);
      apply(handle_, "step", {}, step);
      apply(handle_, "value", {}, value());
    } else {
      apply(handle_, "max", {}, maximum - minimum);
      apply(handle_, "value", {}, value() - minimum);
    }
  }

  void RangeControl::rangeChanged(bool) {
    if (handle_) configureLayout();
  }

  void RangeControl::valueChanged() {
    if (!handle_) return;
    apply(handle_, "value", {}, type_ == Type::ProgressBar ? value() - range().minimum : value());
  }

  void ProgressBar::configureLayout() {
    RangeControl::configureLayout();
    apply(handle_,"indeterminate",{},indeterminate_);
  }

  void ProgressBar::setIndeterminate(bool value) {
    if(indeterminate_==value)return;
    indeterminate_=value;
    if(handle_)apply(handle_,"indeterminate",{},value);
  }

  void Slider::receiveValue(int event, double candidate) {
    const auto [minimum, maximum, step] = range();
    if (event < 1 || event > 3 || !effectivelyEnabled() || !std::isfinite(candidate)
      || candidate < minimum || candidate > maximum) return;
    const auto steps = (candidate - minimum) / step;
    if (!std::isfinite(steps) || std::abs(steps - std::round(steps)) > 1e-7) return;
    if (acceptUserValue(candidate)) events.publish(ValueChanged{value()});
    // Retain the existing browser-specific input/commit callback policy
    // without duplicating the shared imperative value model.
    if (declarativeEvent_) declarativeEvent_(event, ValueChanged{candidate});
  }

  bool portable_detail_dispatch_range(Element& element, int event, double value) {
    auto* slider = dynamic_cast<Slider*>(&element);
    if (!slider) return false;
    slider->receiveValue(event, value);
    return true;
  }

  void SpinBox::receiveValue(int event, double candidate) {
    if (!effectivelyEnabled() || !std::isfinite(candidate)) return;
    if (event == 8 || event == 9) {
      if (candidate != -1 && candidate != 1) return;
      if (event == 8) candidate = value() + candidate * range().step;
      else candidate = candidate < 0 ? range().minimum : range().maximum;
    } else if (event != 7) return;
    // Native SpinBox accepts any finite decimal, clamps to its range and
    // steps relative to the current value rather than snapping to a grid.
    const bool changed = acceptUserValue(std::clamp(candidate, range().minimum, range().maximum));
    apply(handle_, "spinRestore");
    if (changed) events.publish(ValueChanged{value()});
  }

  bool portable_detail_dispatch_spin(Element& element, int event, double value) {
    auto* spin = dynamic_cast<SpinBox*>(&element);
    if (!spin) return false;
    spin->receiveValue(event, value);
    return true;
  }

  void Separator::setOrientation(Orientation axis) {
    if (axis == orientation_) return;
    orientation_ = axis;
    if (handle_) configureLayout();
  }

  void Separator::configureLayout() {
    apply(handle_, "separatorAxis", {}, int(orientation_));
  }

  void DatePicker::setValue(Date value) {
    auto number = detail::dateNumber(value);
    if (value == value_) return;
    if (handle_) apply(handle_, "pickerValue", {}, number);
    value_ = value;
  }
  void DatePicker::configureLayout() {
    apply(handle_, "pickerValue", {}, detail::dateNumber(value_));
  }
  void ColorPicker::setValue(Color value) {
    if (value == value_) return;
    if (handle_) apply(handle_, "pickerValue", {}, detail::colorNumber(value));
    value_ = value;
  }
  void ColorPicker::configureLayout() {
    apply(handle_, "pickerValue", {}, detail::colorNumber(value_));
  }

  std::string TextInput::normalize(std::string value) const {
    normalizeSingleLine(value);
    if (multiline_) {
      // HTML textareas expose LF even when source input uses CRLF or CR.
      std::string normalized;
      normalized.reserve(value.size());
      for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\r') {
          normalized += '\n';
          if (i + 1 < value.size() && value[i + 1] == '\n') ++i;
        } else normalized += value[i];
      }
      value = std::move(normalized);
    }
    return value;
  }

  void TextInput::projectSuggestions() {
    if (!handle_) return;
    apply(handle_, "suggestionsBegin");
    for (const auto& entry : suggestions_.options) {
      apply(handle_, "suggestion", entry.submittedValue(), entry.inactive);
      apply(handle_, "suggestionLabel", entry.text);
    }
    apply(handle_, "suggestionsCommit", {}, suggestions_.options.size());
    projectedSuggestions_ = handle_;
  }

  void TextInput::setSuggestions(Datalist entries) {
    if (multiline_ && !entries.options.empty()) throw std::invalid_argument("Datalist requires TextInput");
    detail::validateDatalist(entries);
    if (entries == suggestions_) return;
    suggestions_ = std::move(entries);
    projectSuggestions();
  }

  void TextInput::receiveSuggestion(double index) {
    if (!editable() || multiline_ || password_ || !std::isfinite(index) ||
        index < 0 || std::trunc(index) != index || index >= double(suggestions_.options.size())) return;
    const auto& option = suggestions_.options[static_cast<std::size_t>(index)];
    if (option.inactive) return;
    auto candidate = option.submittedValue();
    if (isTemporalInput(kind_) && !validInputValue(kind_, candidate)) return;
    const auto revision=validationRevision();
    if ((limitLength_ && portable_detail::countGraphemes(candidate) > limitLength_) ||
        (validate_ && !validate_(candidate)) || candidate == value_) return;
    const bool accepted=revision==validationRevision();
    setValue(std::move(candidate));
    refreshValidation(accepted);
    setValidationInteracted(true);
    events.publish(TextChanged{value_});
  }

  bool portable_detail_dispatch_suggestion(Element& element, double index) {
    auto* input = dynamic_cast<TextInput*>(&element);
    if (!input) return false;
    input->receiveSuggestion(index);
    return true;
  }

  void TextInput::setValue(std::string value) {
    value = normalize(std::move(value));
    if (value == value_) return;
    validateAssignedValue(value);
    portable_detail::countGraphemes(value); // Reject invalid UTF-8 before mutating.
    if (handle_) apply(handle_, "textValue", value);
    value_ = std::move(value);
    selection_.reset();
    refreshValidation();
  }

  void TextInput::select(std::size_t anchor, std::size_t caret) {
    anchor = std::min(anchor, value_.size());
    caret = std::min(caret, value_.size());
    selection_ = std::pair{anchor, caret};
    if (handle_) apply(handle_, "selection", std::to_string(anchor), caret);
  }

  void TextInput::setPlaceholder(std::string value) {
    if (handle_) apply(handle_, "placeholder", value);
    placeholder_ = std::move(value);
  }

  bool TextInput::editable() const { return !readOnly_ && effectivelyEnabled(); }

  void TextInput::setReadOnly(bool value) {
    if (handle_) {
      apply(handle_, "readOnly", {}, value);
      if (value && !readOnly_) apply(handle_, "cancelComposition", value_);
    }
    readOnly_ = value;
  }

  void TextInput::setPassword(bool value) {
    validatePassword(value);
    if (multiline_ && value)
      throw std::invalid_argument("Password masking is not supported for portable TextArea");
    if (handle_) apply(handle_, "password", {}, value);
    password_ = value;
  }

  void TextInput::setInputKind(InputKind kind) {
    if (kind == kind_) return;
    validateKind(kind);
    kind_ = kind;
    auto normalized = normalize(value_);
    if (handle_) {
      apply(handle_, "inputKind", std::string(inputKindName(kind)));
      apply(handle_, "textValue", normalized);
    }
    if (normalized != value_) {
      value_ = std::move(normalized);
      selection_.reset();
    }
    refreshValidation();
  }

  void TextInput::validityChanged() const {
    if (handle_) {
      apply(handle_, "validationState", {}, static_cast<int>(validationState()));
      apply(handle_, "validationInteracted", {}, validationInteracted());
    }
  }

  void TextInput::requiredChanged() {
    if (handle_) apply(handle_, "required", {}, required_);
  }

  void TextInput::updateTextOptions() {
    if (!handle_) return;
    apply(handle_, "wrap", {}, wrap_);
    apply(handle_, "acceptTab", {}, tab_);
    apply(handle_, "acceptEnter", {}, enter_);
  }

  void TextInput::configureLayout() {
    if (!multiline_ && projectedSuggestions_ != handle_ && !suggestions_.options.empty()) projectSuggestions();
    apply(handle_, "placeholder", placeholder_);
    apply(handle_, "readOnly", {}, readOnly_);
    apply(handle_, "inputKind", std::string(inputKindName(kind_)));
    apply(handle_, "password", {}, password_);
    requiredChanged();
    validityChanged();
    updateTextOptions();
    // textValue is applied only when different, so ordinary style/box updates
    // do not reset selection or composition.
    apply(handle_, "syncTextValue", value_);
    if (selection_) apply(handle_, "selection", std::to_string(selection_->first), selection_->second);
    selection_.reset();
  }

  void TextInput::receiveEdit() {
    std::string candidate;
    std::size_t count{};
    try {
      candidate = normalize(portable_detail::readText(handle_));
      count = portable_detail::countGraphemes(candidate);
    } catch (const std::invalid_argument&) {
      apply(handle_, "restoreTextValue", value_);
      return;
    }
    const auto revision=validationRevision();
    if (!editable() || (limitLength_ && count > limitLength_) || (validate_ && !validate_(candidate))) {
      apply(handle_, "restoreTextValue", value_);
      return;
    }
    // Update the projection's committed snapshot, including normalized
    // input. On Web this is a no-op for an ordinary accepted edit.
    apply(handle_, "syncTextValue", candidate);
    const bool accepted=revision==validationRevision();
    if (candidate == value_) { refreshValidation(accepted); return; }
    value_ = std::move(candidate);
    refreshValidation(accepted);
    setValidationInteracted(true);
    events.publish(TextChanged{value_});
  }

  std::size_t TextInput::graphemeCount() const { return portable_detail::countGraphemes(value_); }
  void TextInput::receiveSubmit() {
    if(editable())setValidationInteracted(true);
    auto alive = lifetime();
    if (validInputValue(kind_, value_, required_)) events.publish(Submitted{value_});
    if (!alive.expired()) detail::submitContainingForm(*this);
  }

  void TextArea::setWrap(bool value) { wrap_ = value; updateTextOptions(); }
  void TextArea::setAcceptTab(bool value) { tab_ = value; updateTextOptions(); }
  void TextArea::setAcceptEnter(bool value) { enter_ = value; updateTextOptions(); }

  bool portable_detail_dispatch_text(Element& element, int event) {
    auto* input = dynamic_cast<TextInput*>(&element);
    if (!input) return false;
    if (event == 4) input->receiveEdit();
    else if (event == 5) input->receiveSubmit();
    return true;
  }

  Panel::Panel(Orientation orientation, float spacing)
    : Element(Type::Panel), orientation_(orientation), spacing_(spacing) {
    if (!std::isfinite(spacing) || spacing < 0)
      throw std::invalid_argument("Invalid panel spacing");
  }

  void Panel::setOrientation(Orientation axis) {
    if (axis != Orientation::Vertical && axis != Orientation::Horizontal)
      throw std::invalid_argument("Invalid panel orientation");
    if (orientation_ == axis) return;
    if (handle_) apply(handle_, "orientation", {}, int(axis));
    orientation_ = axis;
  }

  void Panel::configureLayout() {
    apply(handle_, "orientation", {}, int(orientation_));
    apply(handle_, "spacing", {}, spacing_);
  }

  void Panel::checkChild(const Element* child) const {
    if (!child || child->parent_ || child->context_)
      throw std::invalid_argument("Expected detached child");
    if (!allowsChild(type_, child->type_, children_.size()))
      throw std::invalid_argument("Invalid semantic parent/child relationship");
    if (type_ == Type::Table) {
      std::vector<Type> sequence;
      for (const auto& current : children_) sequence.push_back(current->widgetType());
      sequence.push_back(child->widgetType());
      if (!detail::validTableChildren(sequence)) throw std::invalid_argument("Invalid table child order");
    }
    detail::checkFormNesting(*this, *child);
    for (const Element* p = this; p; p = p->parent_)
      if (p == child) throw std::invalid_argument("Tree cycle");
  }

  Element& Panel::add(std::unique_ptr<Element>&& child) {
    checkChild(child.get());
    children_.push_back(std::move(child));
    auto& added = *children_.back();
    added.parent_ = this;
    if (context_) {
      try {
        added.attach(context_);
        added.placeBackend(this, children_.size() - 1);
      } catch (...) {
        added.detach();
        added.parent_ = nullptr;
        children_.pop_back();
        throw;
      }
    }
    added.parentChanged();
    return added;
  }

  std::unique_ptr<Element> Panel::remove(Element& child) {
    auto it = std::ranges::find(children_, &child, &std::unique_ptr<Element>::get);
    if (it == children_.end()) return {};
    if (context_) context_->checkMutation();
    child.detach();
    child.parent_ = nullptr;
    auto result = std::move(*it);
    children_.erase(it);
    return result;
  }

  void Panel::moveChild(Element& child, std::size_t index) {
    if (context_) context_->checkMutation();
    if (type_ == Type::Fieldset && !children_.empty() &&
        ((child.widgetType() == Type::Legend && index != 0) ||
         (children_.front()->widgetType() == Type::Legend && child.widgetType() != Type::Legend && index == 0)))
      throw std::invalid_argument("Legend must remain the first child");
    if (type_ == Type::Details && !children_.empty() &&
        ((child.widgetType()==Type::Summary && index!=0) ||
         (children_.front()->widgetType()==Type::Summary && child.widgetType()!=Type::Summary && index==0)))
      throw std::invalid_argument("Summary must remain first");
    if (type_ == Type::Table && child.parent() == this && index < children_.size()) {
      std::vector<Type> sequence;
      for (const auto& current : children_) if (current.get() != &child) sequence.push_back(current->widgetType());
      sequence.insert(sequence.begin()+index, child.widgetType());
      if (!detail::validTableChildren(sequence)) throw std::invalid_argument("Invalid table child order");
    }
    if (!reorder(child, index)) return;
    if (context_) placeChildren();
  }

  void Panel::placeChildren() {
    for (std::size_t i = 0; i < children_.size(); ++i)
      children_[i]->placeBackend(this, i);
  }

  void Panel::attach(Context* context) {
    Element::attach(context);
    try {
      for (auto& child : children_) child->attach(context);
      placeChildren();
    } catch (...) {
      detach();
      throw;
    }
  }

  void Panel::detach() noexcept {
    for (auto& child : children_) child->detach();
    Element::detach();
  }

  Context::Context() {
#ifdef LB_UI_WEB
    portable_detail::initializeViewport();
#endif
  }

  Context::~Context() {
    portable_detail::clearDeclarativeContext(this);
    root_.reset();
    if (activeContext == this) {
      activeContext = nullptr;
      resetRoot();
    }
  }

  namespace {
    detail::ViewportState& hostViewport() {
      static detail::ViewportState viewport;
      return viewport;
    }
  }

  ViewportMetrics Context::viewportMetrics() const { return hostViewport().get(); }
  core::EventDispatcher& Context::viewportEvents() { return hostViewport().events(); }

  bool portable_detail::publishViewport(ViewportMetrics metrics) {
    return hostViewport().set(metrics);
  }

  void Context::update() { portable_detail::updateContext(this); portable_detail::refreshOverlayAnchors(); }

  void Context::setTheme(std::shared_ptr<const Theme> theme) {
    if (activeContext == this || portable_detail::ownsDeclarativeRoot(this))
      portable_detail::projectTheme(theme.get());
    activeTheme_ = std::move(theme);
  }

  void Context::checkMutation() const {
    if (core::EventDispatcher::dispatching())
      throw std::logic_error("Defer removal until input dispatch returns");
  }

  void Context::setHead(document::Head head) {
    checkMutation();
    if (root_ || portable_detail::ownsDeclarativeRoot(this))
      throw std::logic_error("Set document Head before mounting UI");
    head_ = std::move(head);
  }

  void Context::setDirection(Direction value) {
    if (direction_ == value) return;
    if (activeContext == this || portable_detail::ownsDeclarativeRoot(this))
      apply(0, "direction", directionName(value));
    direction_ = value;
  }

  void Context::setLanguage(std::string value) {
    if (language_ == value) return;
    if (activeContext == this || portable_detail::ownsDeclarativeRoot(this))
      apply(0, "language", value, 1);
    language_ = std::move(value);
  }

  void Context::setRoot(std::unique_ptr<Element> root) {
    checkMutation();
    if (root && requiresDocumentParent(root->type_))
      throw std::invalid_argument("This semantic element requires a document parent");
    if (root && (root->parent_ || root->context_))
      throw std::invalid_argument("Expected detached root");
    if (root && ((activeContext && activeContext != this) || portable_detail::hasDeclarativeRoot()))
      throw std::logic_error("The portable backend already has a UI root");
    if (!root) {
      portable_detail::clearDeclarativeContext(this);
      root_.reset();
      if (activeContext == this) {
        activeContext = nullptr;
        apply(0, "reset");
      }
      return;
    }
    const bool starting = !root_;
    try {
      if (starting) {
        apply(0, "reset");
        apply(0, "start");
        portable_detail::applyDocumentHead(this);
        apply(0, "direction", directionName(direction_));
        apply(0, "language", language_, 1);
        portable_detail::projectTheme(activeTheme_.get());
      }
      root->attach(this);
      root->placeBackend(nullptr, 0);
    } catch (...) {
      root->detach();
      if (starting) resetRoot();
      throw;
    }
    root_ = std::move(root);
    activeContext = this;
  }

  namespace portable_detail {
    void applyDocumentHead(Context* context) {
      if (!context) return;
      const auto& head = context->head_;
      if (head.empty()) {
        if (context->onDocumentTitle) context->onDocumentTitle(head.title());
        return;
      }
      apply(0, "headBegin");
      if (head.title()) apply(0, "headTitle", *head.title());
      for (const auto& [name, content] : head.meta())
        apply(0, "headMeta", name + "\n" + content);
      if (head.icon()) apply(0, "headIcon", *head.icon());
      for (const auto& sheet : head.styles())
        apply(0, sheet.linked ? "headLink" : "headStyle", sheet.value);
      apply(0, "headCommit");
      if (context->onDocumentTitle) context->onDocumentTitle(head.title());
    }

    bool hasImperativeRoot() { return activeContext != nullptr; }
    void clearImperativeRoot() {
      if (activeContext) activeContext->setRoot({});
    }
    int mountDeclarativeWidget(Element& widget) {
      widget.mountBackend(nullptr);
      return widget.handle_;
    }
    void placeDeclarativeWidget(Element& widget, Panel* parent, std::size_t index) {
      // The declarative reconciler owns these retained widgets. Placement and
      // logical ancestry use the same mounted-element operation as Panel.
      if (widget.context_ || (parent && parent->context_))
        throw std::logic_error("Expected declaratively managed widgets");
      widget.placeBackend(parent, index);
    }
    void observeSlider(Slider& slider, std::function<void(int, const ValueChanged&)> callback) {
      slider.declarativeEvent_ = std::move(callback);
    }
    void refreshOverlayAnchors() {
      std::vector<int> ids;
      for (const auto& [id,e] : liveWidgets) if (dynamic_cast<Portal*>(e)) ids.push_back(id);
      for (auto id : ids) {
        auto it=liveWidgets.find(id); if(it==liveWidgets.end()) continue;
        auto& portal=*static_cast<Portal*>(it->second);
        if (!portal.anchor_) continue;
        auto* anchor=portal.anchor_();
        int handle=0;
        for (const auto& [candidate,e]:liveWidgets) if(e==anchor && e!=&portal) { handle=candidate; break; }
        if (handle!=portal.anchorHandle_) {
          auto previous=portal.anchorHandle_;
          portal.anchorHandle_=handle;
          portal.project();
          if (!handle && previous) if(auto* popup=dynamic_cast<Popup*>(&portal)) popup->dismiss(DismissReason::AnchorRemoved);
        }
      }
      if(!ids.empty()) apply(0,"overlayRefresh");
    }
    void dispatchWidgetEvent(int id, int event, double value) {
      auto it = liveWidgets.find(id);
      if (it == liveWidgets.end()) return;
      if (event >= 1 && event <= 3) portable_detail_dispatch_range(*it->second, event, value);
      else if (event == 4 || event == 5) portable_detail_dispatch_text(*it->second, event);
      else if (event == 6) portable_detail_dispatch_selection(*it->second, value);
      else if (event >= 7 && event <= 9) portable_detail_dispatch_spin(*it->second, event, value);
      else if ((event == 12 || event == 13) && std::isfinite(value) && std::trunc(value) == value
        && value >= 0 && value <= 4294967295.0 && interactive(id)) {
        if (event == 12) {
          auto* picker = dynamic_cast<DatePicker*>(it->second);
          if (!picker || value > 99991231.0) return;
          DatePicker::Date date;
          try { date = detail::dateFromNumber(static_cast<int>(value)); }
          catch (const std::invalid_argument&) {
            apply(id, "pickerValue", {}, detail::dateNumber(picker->value()));
            return;
          }
          if (date != picker->value()) {
            picker->setValue(date);
            picker->events.publish(DateChanged(date));
          }
        } else if (auto* picker = dynamic_cast<ColorPicker*>(it->second)) {
          auto color = detail::colorFromNumber(static_cast<std::uint32_t>(value));
          if (color != picker->value()) {
            picker->setValue(color);
            picker->events.publish(ColorChanged(color));
          }
        }
      }
      else if (event == 11) portable_detail_dispatch_suggestion(*it->second, value);
      else if (event == 10 && std::isfinite(value) && value >= 0
        && value < double(std::numeric_limits<int>::max()) && std::trunc(value) == value
        && interactive(id)) {
        auto& rich = it->second->richText();
        if (!rich) return;
        auto links = rich->links();
        auto index = static_cast<std::size_t>(value);
        if (index < links.size()) it->second->events.publish(LinkActivated(links[index].href, index));
      }
      else if (event == 14) {
        if (auto* label = dynamic_cast<Label*>(it->second)) label->activateAssociation();
      } else if (event == 15) {
        if (auto* form = dynamic_cast<Form*>(it->second)) form->submit();
      } else if (event == 16) {
        if (auto* form = dynamic_cast<Form*>(it->second)) form->reset();
      } else if (event == 17) {
        if(auto* summary=dynamic_cast<Summary*>(it->second); summary && interactive(id)) summary->activateButton();
      } else if (event == 18 && std::isfinite(value) && std::trunc(value)==value) {
        if (auto* popup=dynamic_cast<Popup*>(it->second)) {
          if (value==int(DismissReason::Escape) && popup->dismissOnEscape()) popup->dismiss(DismissReason::Escape);
          else if (value==int(DismissReason::OutsidePress) && popup->dismissOnOutsideClick()) popup->dismiss(DismissReason::OutsidePress);
          else if (value==int(DismissReason::AnchorRemoved)) popup->dismiss(DismissReason::AnchorRemoved);
        }
      } else if (event == 19) {
        if (auto* file=dynamic_cast<FileInput*>(it->second)) {
          auto result=takeFiles(id);
          if (interactive(id)) file->receiveSelection(std::move(result));
          else file->receiveSelection(std::optional<SelectedFiles>{});
        }
      } else if (event == 0) {
        if (auto* button = dynamic_cast<Button*>(it->second)) button->activateButton();
        else portable_detail_dispatch_toggle(*it->second);
      }
    }
  }
}
