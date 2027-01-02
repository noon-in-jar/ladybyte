#include "style_tree.h"
#include <ladybyte/ui/detail/system_colors.h>
#include <ladybyte/css.h>
#include <ladybyte/ui/detail/layer_cascade.h>
#include <ladybyte/ui/detail/registered_css.h>
#include <ladybyte/ui/detail/media_css.h>
#include <ladybyte/ui/image_model.h>
#include <algorithm>
#include <sstream>

namespace ladybyte::ui::ios_detail {
  BackgroundPaint backgroundPaint(const BasicCssStyle& style, bool sceneRoot, bool visible) {
    const auto background=style.backgroundCurrentColor&&style.foreground?style.foreground:style.background;
    if (sceneRoot) return {visible ? background : std::nullopt, {}, background.has_value()};
    return {{}, background, background.has_value()};
  }

  BackgroundPaint usedBackgroundPaint(const UsedStyle& used,bool sceneRoot,bool visible) {
    auto paint=backgroundPaint(used.style,sceneRoot,visible);
    if(!sceneRoot||!used.sceneCanvas)return paint;
    const auto canvas=*used.sceneCanvas;
    if(!paint.scene)paint.scene=canvas;
    else {
      const auto root=*paint.scene;
      // The validated palette supplies an opaque Canvas. Blend the
      // already-projected brush once, retaining the original brush/alpha
      // in UsedStyle for other presentation and author comparisons.
      const unsigned alpha=root.alpha;
      auto channel=[alpha](unsigned src,unsigned dst) {
        return static_cast<std::uint8_t>((src*alpha+dst*(255-alpha)+127)/255);
      };
      paint.scene=Color{channel(root.red,canvas.red),channel(root.green,canvas.green),
        channel(root.blue,canvas.blue),255};
    }
    // A native root content background must not paint over the baseline.
    paint.suppressNative=true;
    return paint;
  }

  UniformBorder uniformBorder(const BasicCssStyle& style) {
    UniformBorder result;
    struct Edge { float width{}; BorderStyle kind = BorderStyle::Solid; std::optional<Color> color; bool operator==(const Edge&) const = default; };
    auto resolve = [&](const detail::Line& line) {
      auto kind = line.style.value_or(BorderStyle::Solid);
      const auto width = kind == BorderStyle::None || kind == BorderStyle::Hidden ? 0.f
        : line.width.value_or(line.style ? 3.f : 0.f);
      return width == 0 ? Edge{} : Edge{width, kind, line.currentColor ? style.foreground : line.color};
    };
    const auto first = resolve(style.frame.sides.front());
    result.mixedSides = (first.width && first.kind != BorderStyle::Solid)
      || std::ranges::any_of(style.frame.sides, [&](const auto& line) { return resolve(line) != first; });
    if (!result.mixedSides) { result.width = first.width; result.color = first.color; }
    result.radius = style.frame.corners.front().value_or(0);
    result.mixedCorners = std::ranges::any_of(style.frame.corners, [&](const auto& radius) {
      return radius.value_or(0) != result.radius;
    });
    if (result.mixedCorners || std::ranges::any_of(style.frame.radiusAxes,[](const auto& a){return a.relativeOrElliptical();})) {
      result.cornerShape=style.frame;
      result.radius=0;
    }
    const auto& outline = style.frame.outline;
    result.outline = outline.width || outline.style || outline.color || outline.currentColor || style.frame.offset;
    return result;
  }

  UniformBorder presentationBorder(const UniformBorder& author,const UsedStyle& used) {
    auto paint=author;
    const auto resolved=uniformBorder(used.style);
    if(!author.mixedSides&&!resolved.mixedSides)paint.color=resolved.color;
    else if(resolved.mixedSides) {
      // Avoid pretending to support a nonuniform native stroke, while the
      // stored author border remains the layout contract.
      paint.width=0;paint.color.reset();
    }
    return paint;
  }

  namespace {
    std::string reference(const std::string& base, std::string path) {
      if (!path.contains("://")) {
        if (path.empty() || path.starts_with('/') || path.contains(':'))
          throw std::invalid_argument("Invalid stylesheet import");
        path = base.substr(0, base.rfind('/') + 1) + path;
      }
      detail::validateImageUri(path); // Shared canonical public bundle URI grammar.
      return path;
    }
  }

  StyleTree::StyleTree(Loader loader, Warning warning, const std::vector<std::string>& manifest, float nativeDefaultFontSize)
    : loader_(std::move(loader)), warning_(std::move(warning)), nativeDefaultFontSize_(nativeDefaultFontSize) {
    for (const auto& uri : manifest) append(manifest_, uri);
    reset();
  }
  css::MediaEnvironment StyleTree::currentMediaEnvironment() const {
    auto media=detail::mediaEnvironment(viewport_.dynamic,viewport_,true);
    if(mediaRulesSeen_&&preferredDarkLookup_)media.preferredDark=preferredDarkLookup_();
    if(mediaRulesSeen_&&mediaResolutionLookup_) {
      auto scale=mediaResolutionLookup_();
      if(scale&&std::isfinite(*scale)&&*scale>0)media.resolutionDppx=scale;
    }
    if(mediaRulesSeen_&&reducedMotionLookup_)media.reducedMotion=reducedMotionLookup_();
    if(mediaRulesSeen_&&inputCapabilitiesLookup_)media.input=inputCapabilitiesLookup_();
    if(mediaRulesSeen_&&accessibilityPreferencesLookup_)media.accessibility=accessibilityPreferencesLookup_();
    if(mediaRulesSeen_&&outputCapabilitiesLookup_)media.output=outputCapabilitiesLookup_();
    if(mediaRulesSeen_&&rendererColorLookup_)media.rendererColor=rendererColorLookup_();
    if(mediaRulesSeen_&&videoColorLookup_)media.video=videoColorLookup_();
    if(mediaRulesSeen_&&displayModeLookup_)media.displayMode=displayModeLookup_();
    if(mediaRulesSeen_&&updateCapabilityLookup_)media.update=updateCapabilityLookup_();
    if(mediaRulesSeen_&&overflowCapabilitiesLookup_)media.overflow=overflowCapabilitiesLookup_();
    if(mediaRulesSeen_&&invertedColorsLookup_)media.invertedColors=invertedColorsLookup_();
    if(mediaRulesSeen_&&environmentBlendingLookup_)media.environmentBlending=environmentBlendingLookup_();
    if(mediaRulesSeen_&&navControlsLookup_)media.navControls=navControlsLookup_();
    if(mediaRulesSeen_&&scriptingLookup_)media.scripting=scriptingLookup_();
    if(mediaRulesSeen_&&viewportSegmentsLookup_) {
      media.segments=viewportSegmentsLookup_();
      if(media.segments.horizontal==0)media.segments.horizontal.reset();
      if(media.segments.vertical==0)media.segments.vertical.reset();
    }
    if(mediaRulesSeen_&&displayCharacteristicsLookup_)media.displayCharacteristics=displayCharacteristicsLookup_();
    if(mediaRulesSeen_&&reducedDataLookup_)media.reducedData=reducedDataLookup_();
    if(mediaDark_!=media.preferredDark||mediaDppx_!=media.resolutionDppx||
        mediaReducedMotion_!=media.reducedMotion||mediaInput_!=media.input||
        mediaAccessibility_!=media.accessibility||mediaOutput_!=media.output||mediaRendererColor_!=media.rendererColor||mediaVideoColor_!=media.video||mediaDisplayMode_!=media.displayMode||mediaUpdate_!=media.update||mediaOverflow_!=media.overflow||mediaInvertedColors_!=media.invertedColors||mediaEnvironmentBlending_!=media.environmentBlending||mediaNavControls_!=media.navControls||mediaScripting_!=media.scripting||mediaSegments_!=media.segments||mediaDisplayCharacteristics_!=media.displayCharacteristics||mediaReducedData_!=media.reducedData) {
      propertyRegistry_.reset();
      mediaDark_=media.preferredDark;mediaDppx_=media.resolutionDppx;
      mediaReducedMotion_=media.reducedMotion;mediaInput_=media.input;mediaAccessibility_=media.accessibility;mediaOutput_=media.output;mediaRendererColor_=media.rendererColor;mediaVideoColor_=media.video;mediaDisplayMode_=media.displayMode;mediaUpdate_=media.update;mediaOverflow_=media.overflow;mediaInvertedColors_=media.invertedColors;mediaEnvironmentBlending_=media.environmentBlending;mediaNavControls_=media.navControls;mediaScripting_=media.scripting;mediaSegments_=media.segments;mediaDisplayCharacteristics_=media.displayCharacteristics;mediaReducedData_=media.reducedData;
    }
    return media;
  }
  bool StyleTree::viewportUnits(ViewportUnitReferences value) {
    const bool changed=viewport_!=value;
    if(changed){viewport_=value;propertyRegistry_.reset();}
    const bool hostChanged=refreshMediaEnvironment();
    return changed||hostChanged;
  }
  bool StyleTree::refreshMediaEnvironment() {
    const auto media=currentMediaEnvironment();
    const bool hostChanged=viewportMediaDark_!=media.preferredDark||viewportMediaDppx_!=media.resolutionDppx||
      viewportMediaReducedMotion_!=media.reducedMotion||viewportMediaInput_!=media.input||
      viewportMediaAccessibility_!=media.accessibility||viewportMediaOutput_!=media.output||
      viewportMediaRendererColor_!=media.rendererColor||viewportMediaVideoColor_!=media.video||viewportMediaDisplayMode_!=media.displayMode||viewportMediaUpdate_!=media.update||viewportMediaOverflow_!=media.overflow||viewportMediaInvertedColors_!=media.invertedColors||viewportMediaEnvironmentBlending_!=media.environmentBlending||viewportMediaNavControls_!=media.navControls||viewportMediaScripting_!=media.scripting||viewportMediaSegments_!=media.segments||viewportMediaDisplayCharacteristics_!=media.displayCharacteristics||viewportMediaReducedData_!=media.reducedData;
    viewportMediaDark_=media.preferredDark;viewportMediaDppx_=media.resolutionDppx;
    viewportMediaReducedMotion_=media.reducedMotion;viewportMediaInput_=media.input;
    viewportMediaAccessibility_=media.accessibility;viewportMediaOutput_=media.output;viewportMediaRendererColor_=media.rendererColor;viewportMediaVideoColor_=media.video;viewportMediaDisplayMode_=media.displayMode;viewportMediaUpdate_=media.update;viewportMediaOverflow_=media.overflow;viewportMediaInvertedColors_=media.invertedColors;viewportMediaEnvironmentBlending_=media.environmentBlending;viewportMediaNavControls_=media.navControls;viewportMediaScripting_=media.scripting;viewportMediaSegments_=media.segments;viewportMediaDisplayCharacteristics_=media.displayCharacteristics;viewportMediaReducedData_=media.reducedData;
    return hostChanged;
  }

  void StyleTree::reset() { focusedHandle_=hoveredHandle_=activeHandle_=0;hoveredLink_=activeLink_=focusedLink_=hoveredInline_=activeInline_=0;focusVisible_=false;nodes_.clear(); globals_ = manifest_; direction_ = Direction::LeftToRight; language_.clear(); documentStyles_.clear(); propertyRegistry_.reset(); themeTokens_.reset();lightTokens_.reset();darkTokens_.reset(); }
  bool StyleTree::direction(int handle, std::optional<Direction> value) {
    if (!handle) {
      auto next = value.value_or(Direction::LeftToRight);
      if (direction_ == next) return false;
      direction_ = next;
    } else {
      auto& current = nodes_.at(handle).direction;
      if (current == value) return false;
      current = value;
    }
    return true;
  }
  bool StyleTree::language(int handle,std::optional<std::string> value) {
    if(!handle) {
      auto next=value.value_or("");
      if(language_==next)return false;
      language_=std::move(next);
    } else {
      auto& current=nodes_.at(handle).language;
      if(current==value)return false;
      current=std::move(value);
    }
    return true;
  }
  void StyleTree::add(int handle, Type type, std::optional<float> nativeFontSize) {
    nodes_.emplace(handle, Node{type,nativeFontSize});
  }
  void StyleTree::remove(int handle) {
    auto found=nodes_.find(handle);
    if(found==nodes_.end())return;
    for(int current=focusedHandle_;current;) {
      if(current==handle){focusedHandle_=0;focusedLink_=0;focusVisible_=false;break;}
      current=nodes_.at(current).parent;
    }
    for(auto* slot:{&hoveredHandle_,&activeHandle_})
      for(int current=*slot;current;current=nodes_.at(current).parent)
        if(current==handle){*slot=0;break;}
    if(!hoveredHandle_)hoveredLink_=hoveredInline_=0;
    if(!activeHandle_)activeLink_=activeInline_=0;
    auto& node=found->second;
    if(node.parent)std::erase(nodes_.at(node.parent).children,handle);
    for(auto child:node.children)nodes_.at(child).parent=0;
    nodes_.erase(handle);
  }
  bool StyleTree::place(int handle, int parent, std::optional<size_t> index) {
    auto& node=nodes_.at(handle);
    if(node.parent==parent && (!parent||!index))return false;
    for(int ancestor=parent;ancestor;ancestor=nodes_.at(ancestor).parent)
      if(ancestor==handle)throw std::logic_error("Style tree cycle");
    if(parent) {
      auto& children=nodes_.at(parent).children;
      const auto count=children.size()-(node.parent==parent?1:0);
      if(index.value_or(count)>count)throw std::out_of_range("Style tree placement index");
      if(node.parent==parent && children.at(*index)==handle)return false;
    }
    if(node.parent)std::erase(nodes_.at(node.parent).children,handle);
    node.parent=parent;
    if(parent) {
      auto& children=nodes_.at(parent).children;
      children.insert(children.begin()+index.value_or(children.size()),handle);
    }
    return true;
  }

  bool StyleTree::authoredText(int handle,bool nonempty) {
    auto& node=nodes_.at(handle);
    const bool next=detail::structuralText(node.type)&&nonempty;
    if(next==node.hasAuthoredText)return false;
    node.hasAuthoredText=next;return true;
  }
  bool StyleTree::directionText(int handle,std::string_view text) {
    auto& node=nodes_.at(handle);
    if(!detail::autoTextDirection(node.type))return false;
    auto next=detail::firstStrongDirection(text);
    if(node.textDirection==next)return false;
    node.textDirection=next;return true;
  }
  bool StyleTree::directionPassword(int handle,bool password) {
    auto& node=nodes_.at(handle);
    if(node.password==password)return false;
    node.password=password;return true;
  }
  bool StyleTree::editorState(int handle,std::string_view operation,std::string_view data,double number) {
    auto& node=nodes_.at(handle);
    if(node.type!=Type::TextInput&&node.type!=Type::TextArea)return false;
    if(operation=="validationState") {
      const auto next=static_cast<ValidationState>(static_cast<int>(number));
      if(node.validation==next)return false;
      node.validation=next;return true;
    }
    bool* current=nullptr;
    bool value=false;
    if(operation=="validationInteracted"){current=&node.validationInteracted;value=number!=0;}
    else if(operation=="readOnly"){current=&node.readOnly;value=number!=0;}
    else if(operation=="required"){current=&node.required;value=number!=0;}
    else if(operation=="placeholder"){current=&node.placeholder;value=!data.empty();}
    else if(operation=="displayedEmpty"){current=&node.valueEmpty;value=number!=0;}
    else return false;
    if(*current==value)return false;
    *current=value;return true;
  }
  bool StyleTree::focus(int handle,bool visible,std::size_t link) {
    if(handle&&!nodes_.contains(handle))handle=0;
    if(!handle)link=0;
    visible=handle&&visible;
    if(focusedHandle_==handle&&focusVisible_==visible&&focusedLink_==link)return false;
    if(link&&(!nodes_.at(handle).rich||link>nodes_.at(handle).rich->links().size()))return false;
    focusedHandle_=handle;focusVisible_=visible;focusedLink_=link;return true;
  }
  bool StyleTree::pointerState(int hovered,int active,std::size_t hoverLink,std::size_t activeLink,
      std::size_t hoverInline,std::size_t activeInline) {
    if((hovered&&!nodes_.contains(hovered))||(active&&!nodes_.contains(active)))return false;
    if(!hovered)hoverLink=hoverInline=0;
    if(!active)activeLink=activeInline=0;
    if(hoveredHandle_==hovered&&activeHandle_==active&&hoveredLink_==hoverLink&&activeLink_==activeLink&&
        hoveredInline_==hoverInline&&activeInline_==activeInline)return false;
    auto valid=[&](int owner,std::size_t ordinal) {
      return !ordinal||(nodes_.at(owner).rich&&ordinal<=nodes_.at(owner).rich->links().size());
    };
    if(!valid(hovered,hoverLink))hoverLink=0;
    if(!valid(active,activeLink))activeLink=0;
    auto validInline=[&](int owner,std::size_t ordinal) {
      return !ordinal||std::ranges::any_of(nodes_.at(owner).inlineRanges,
        [ordinal](const auto& range){return range.ordinal==ordinal;});
    };
    if(!validInline(hovered,hoverInline))hoverInline=0;
    if(!validInline(active,activeInline))activeInline=0;
    // The deeper authored identity already carries inclusive anchor
    // ancestry. Only fall back to the link button if no glyph was mapped.
    if(hoverInline)hoverLink=0;
    if(activeInline)activeLink=0;
    if(hoveredHandle_==hovered&&activeHandle_==active&&hoveredLink_==hoverLink&&activeLink_==activeLink&&
        hoveredInline_==hoverInline&&activeInline_==activeInline)return false;
    hoveredHandle_=hovered;activeHandle_=active;hoveredLink_=hoverLink;activeLink_=activeLink;hoveredInline_=hoverInline;activeInline_=activeInline;return true;
  }
  bool StyleTree::rangeState(int handle,RangeConstraintState state) {
    auto& node=nodes_.at(handle);
    if(node.type!=Type::SpinBox||node.rangeConstraint==state)return false;
    node.rangeConstraint=state;return true;
  }
  bool StyleTree::dataAttributes(int handle,DataAttributes value) {
    auto& current=nodes_.at(handle).dataAttributes;
    if(current==value)return false;
    current=std::move(value);return true;
  }
  bool StyleTree::buttonRole(int handle,ButtonRole role) {
    auto& node=nodes_.at(handle);
    if(node.type!=Type::Button||node.buttonRole==role)return false;
    node.buttonRole=role;return true;
  }
  bool StyleTree::radioGroup(int handle,const std::string& group) {
    auto& node=nodes_.at(handle);
    if(node.type!=Type::RadioButton||node.radioGroup==group)return false;
    node.radioGroup=group;return true;
  }
  bool StyleTree::formName(int handle,const std::string& value) {
    auto& current=nodes_.at(handle).formName;
    if(current==value)return false;
    current=value;return true;
  }
  bool StyleTree::attributeFlag(int handle,std::string_view flag,bool value) {
    auto& node=nodes_.at(handle);
    bool* current=nullptr;
    if(flag=="enabled")current=&node.enabled;
    else if(flag=="visible")current=&node.visible;
    else if(flag=="checked")current=&node.checked;
    else if(flag=="defaultChecked"&&(node.type==Type::CheckBox||node.type==Type::RadioButton))current=&node.defaultChecked;
    else if(flag=="indeterminate"&&(node.type==Type::CheckBox||node.type==Type::ProgressBar))current=&node.indeterminate;
    else if(flag=="open")current=&node.open;
    else if(flag=="pickerOpen")current=&node.pickerOpen;
    else if(flag=="modal")current=&node.modal;
    else throw std::invalid_argument("Unknown selector attribute flag");
    if(*current==value)return false;
    *current=value;return true;
  }
  bool StyleTree::richText(int handle,const core::RichText* rich) {
    auto& current=nodes_.at(handle).rich;
    if(rich&&current&&*current==*rich)return false;
    if(!rich&&!current)return false;
    if(rich)current=*rich;else current.reset();
    nodes_.at(handle).inlineRanges=rich?rich->inlineBaseRanges():std::vector<core::RichText::InlineRange>{};
    // Ordinals belong to this exact retained rich tree, never its replacement.
    if(handle==hoveredHandle_)hoveredLink_=hoveredInline_=0;
    if(handle==activeHandle_)activeLink_=activeInline_=0;
    if(handle==focusedHandle_&&focusedLink_) {focusedHandle_=0;focusedLink_=0;focusVisible_=false;}
    return true;
  }
  detail::InlineInteractionState StyleTree::inlineInteraction(const Node& node) const {
    // The host may be hidden or its presentation closed after designation.
    const bool hover=(hoveredLink_||hoveredInline_)&&hoveredHandle_ && &nodes_.at(hoveredHandle_)==&node;
    const bool active=(activeLink_||activeInline_)&&activeHandle_ && &nodes_.at(activeHandle_)==&node;
    const bool focus=focusedLink_&&focusedHandle_&& &nodes_.at(focusedHandle_)==&node;
    if(!hover&&!active&&!focus)return {};
    const auto state=selectorState(node);
    return {hover&&state.cssHovered?hoveredLink_:0,active&&state.cssActive?activeLink_:0,
      focus&&state.focusWithin?focusedLink_:0,focusVisible_,
      hover&&state.cssHovered?hoveredInline_:0,active&&state.cssActive?activeInline_:0};
  }

  State StyleTree::selectorState(const Node& node) const {
    State state{.checked=node.checked,.readOnly=node.readOnly,.required=node.required,
      .placeholderShown=node.placeholder&&node.valueEmpty,.validation=node.validation,.validationInteracted=node.validationInteracted,
      .defaultControl=node.defaultChecked,.indeterminate=node.indeterminate};
    bool visible=true;
    for(auto* current=&node;current;) {
      state.disabled|=!current->enabled;
      visible&=current->visible;
      auto* parent=current->parent?&nodes_.at(current->parent):nullptr;
      if(parent&&parent->type==Type::Details&&!parent->open&&current->type!=Type::Summary)
        visible=false;
      current=parent;
    }
    if(focusedHandle_) {
      const auto* owner=&nodes_.at(focusedHandle_);
      bool eligible=true,within=false;
      for(auto* current=owner;current;) {
        within|=current==&node;
        eligible&=current->enabled&&current->visible;
        auto* parent=current->parent?&nodes_.at(current->parent):nullptr;
        if(parent&&parent->type==Type::Details&&!parent->open&&current->type!=Type::Summary)
          eligible=false;
        current=parent;
      }
      state.focused=eligible&&owner==&node&&!focusedLink_;
      state.focusVisible=state.focused&&focusVisible_;
      state.focusWithin=eligible&&within;
    }
    auto designated=[&](int handle) {
      if(!handle)return false;
      bool within=false,topLayer=false;
      for(auto* current=&nodes_.at(handle);current;) {
        if(!topLayer)within|=current==&node;
        if(!current->visible)return false;
        if(isOverlayType(current->type))topLayer=true;
        const auto* parent=current->parent?&nodes_.at(current->parent):nullptr;
        if(parent&&parent->type==Type::Details&&!parent->open&&current->type!=Type::Summary)return false;
        current=parent;
      }
      return within;
    };
    state.cssHovered=designated(hoveredHandle_);
    state.cssActive=designated(activeHandle_);
    if(node.type==Type::Slider||node.type==Type::SpinBox)state.rangeConstraint=node.rangeConstraint;
    if(node.type==Type::Form||node.type==Type::Fieldset) {
      const auto collect=[&](auto&& self,const Node& candidate)->ValidationState {
        if(!candidate.enabled)return ValidationState::Valid;
        if(candidate.type==Type::TextInput||candidate.type==Type::TextArea)
          return candidate.readOnly?ValidationState::Valid:candidate.validation;
        auto combined=ValidationState::Valid;
        for(auto child:candidate.children) {
          combined=combineValidity(combined,self(self,nodes_.at(child)));
          if(combined==ValidationState::Invalid)break;
        }
        return combined;
      };
      state.validation=state.disabled?ValidationState::Valid:collect(collect,node);
    }
    if(node.type==Type::Details)state.open=node.open;
    else if(node.type==Type::ComboBox||node.type==Type::Select)state.open=node.pickerOpen&&!state.disabled&&visible;
    else if(node.type==Type::Dialog) {state.open=visible;state.modal=visible&&node.modal;}
    else if(node.type==Type::Popup)state.popoverOpen=visible;
    return state;
  }
  void StyleTree::observeSelector(const detail::CssSelector& selector,std::string_view) {
    siblingRulesSeen_|=selector.hasSiblingCombinators();
    structuralRulesSeen_|=selector.hasStructuralTests();
    attributeRulesSeen_|=selector.hasAttributeTests();
    functionalRulesSeen_|=selector.hasFunctionalTests();
    controlStateRulesSeen_|=selector.hasControlStatePseudo();
    validationRulesSeen_|=selector.hasValidationStatePseudo();
    directionRulesSeen_|=selector.hasDirectionTests();
    focusRulesSeen_|=selector.hasFocusStatePseudo();
    pointerRulesSeen_|=selector.hasPointerStatePseudo();
  }

  detail::SelectorNode StyleTree::selectorNode(const Node& node,bool siblings,bool structure,bool attributes,bool functional) const {
    const Node* parent=node.parent?&nodes_.at(node.parent):nullptr;
    const Node* previous=nullptr;
    if(siblings&&parent)for(auto child:parent->children) {
      const auto* sibling=&nodes_.at(child);
      if(sibling==&node)break;
      previous=sibling;
    }
    detail::StructuralPosition position;
    if(structure) {
      position=parent?detail::siblingPosition(parent->children,
        [&](int child){return &nodes_.at(child)==&node;},
        [&](int child){return nodes_.at(child).type==node.type;}):detail::StructuralPosition{1,1,1,1};
      position.empty=node.children.empty()&&!node.hasAuthoredText;
    }
    detail::SelectorNode result{.type=node.type,.id=node.id,.classes=node.classes,.parent=parent,
      .previousSibling=previous,.root=!node.parent,.state=selectorState(node),.structure=position,
      .attributes=attributes?detail::widgetSelectorAttributes(node.type,node.id,node.classes,node.formName,node.direction,node.enabled,node.visible,node.checked,node.type==Type::Dialog?node.visible:node.open,node.dataAttributes,node.language):detail::SelectorAttributes{},
      .defaultLanguage=language_,.defaultDirection=direction_};
    if(attributes&&(node.type==Type::TextInput||node.type==Type::TextArea)) {
      if(node.required)result.attributes.emplace_back("required","");
      if(node.readOnly)result.attributes.emplace_back("readonly","");
    }
    if(attributes&&detail::autoTextDirection(node.type)&&!node.password)
      result.autoDirection=node.rich?detail::firstStrongRichDirection(node.rich->nodes()):node.textDirection;
    if(functional){result.buttonRole=node.buttonRole;result.radioGroup=node.radioGroup;}
    if(functional)for(auto child:node.children)result.children.push_back(&nodes_.at(child));
    return result;
  }
  bool StyleTree::identity(int handle, const std::string& id) {
    auto& value = nodes_.at(handle).id;
    if (value == id) return false;
    value = id;
    return true;
  }
  bool StyleTree::classes(int handle, const std::string& values) {
    std::istringstream input(values);
    std::vector<std::string> classes;
    for (std::string part; input >> part;) classes.push_back(std::move(part));
    auto& value = nodes_.at(handle).classes;
    if (value == classes) return false;
    value = std::move(classes);
    return true;
  }
  void StyleTree::warn(std::string message) {
    if (warnings_.insert(message).second && warning_) warning_(message);
  }
  StyleTree::Declarations StyleTree::declarations(const css::Node& rule) {
    Declarations result;
    for (const auto& declaration : rule.children) {
      if (declaration.kind == css::NodeKind::Declaration && css::customPropertyName(declaration.name)) {
        if (!css::validSubstitutionSyntax(declaration.value)) throw std::invalid_argument("Invalid custom property var()/env()");
        result.raw.push_back(declaration);
        result.dynamic = true;
      } else if (declaration.kind != css::NodeKind::Declaration
          || declaration.name == "border-image" || declaration.name.starts_with("border-image-")) {
        warn("Apple UI CSS skips " + declaration.name);
      } else if (css::hasSubstitution(declaration.value)) {
        if (detail::supportsBasicDeclaration(declaration.name)) {
          if (!css::validSubstitutionSyntax(declaration.value)) throw std::invalid_argument("Invalid var()/env() syntax");
          result.raw.push_back(declaration);
          result.dynamic = true;
        }
        else warn("Apple UI CSS skips " + declaration.name);
      } else if ((detail::cssWideValue(declaration.value)||detail::layerRollbackKeyword(declaration.value)) && detail::supportsBasicDeclaration(declaration.name)) {
        result.raw.push_back(declaration); result.dynamic=true;
      } else {
        const bool relative=detail::hasContextualValue(declaration.value);
        BasicCssStyle probe;
        if (relative ? detail::applyBasicDeclaration(probe,declaration,detail::validationFontLengths)
                     : detail::applyBasicDeclaration(result.simple,declaration)) {
          result.raw.push_back(declaration);
          if (relative || declaration.important || declaration.name == "direction" || detail::logicalDeclaration(declaration.name)) result.dynamic = true;
        }
        else warn("Apple UI CSS skips " + declaration.name);
      }
    }
    return result;
  }
  StyleTree::Declarations StyleTree::parseInline(std::string_view source) {
    auto parsed = css::parse("*{" + std::string(source) + "}");
    if (!parsed) throw std::invalid_argument(parsed.error().message);
    if (parsed->rules.size() != 1 || parsed->rules[0].kind != css::NodeKind::StyleRule
        || parsed->rules[0].name != "*") throw std::invalid_argument("Expected inline declarations");
    return declarations(parsed->rules[0]);
  }
  void StyleTree::validateInline(std::string_view source) { (void)parseInline(source); }
  bool StyleTree::inlineStyle(int handle, std::string_view source) {
    auto& node = nodes_.at(handle);
    if (node.declarations == source) return false;
    auto parsed = parseInline(source);
    node.declarations = source;
    node.local = std::move(parsed);
    return true;
  }
  void StyleTree::appendRules(Sheet& sheet,const css::Node& node,detail::CssSelector selector,std::size_t layerOrdinal,bool warnUnsupportedGenerated,const detail::ScopePath& scopes) {
    for(auto pseudo:{detail::PseudoElement::None,detail::PseudoElement::Before,detail::PseudoElement::After,detail::PseudoElement::Placeholder,detail::PseudoElement::Marker,detail::PseudoElement::Backdrop}) {
      auto origin=selector.forPseudo(pseudo);
      if(origin.arms.empty())continue;
      observeSelector(origin,node.name);
      for(const auto& scope:scopes){if(scope.start)observeSelector(*scope.start,node.name);if(scope.limit)observeSelector(*scope.limit,node.name);}
      if(sheet.rules.size()>=100000)throw std::invalid_argument("Stylesheet rule limit");
      if(pseudo==detail::PseudoElement::None)sheet.rules.push_back({std::move(origin),declarations(node),pseudo,layerOrdinal,scopes});
      else {
        try {
          for(const auto& arm:origin.arms) {
            const auto& subject=arm.compounds.back();
            if(subject.inlineType||(subject.type&&!detail::presentationHost(pseudo,*subject.type)))
              throw std::invalid_argument("Unsupported originating widget for presentation pseudo-element");
          }
          const bool boxes=std::ranges::all_of(origin.arms,[](const auto& arm){
            const auto& subject=arm.compounds.back();
            return subject.type&&detail::generatedContainerHost(*subject.type);
          });
          if(pseudo==detail::PseudoElement::Placeholder||pseudo==detail::PseudoElement::Marker)detail::validateColorPseudoDeclarations(node);
          else if(pseudo==detail::PseudoElement::Backdrop)detail::validateBackdropDeclarations(node);
          else detail::validateGeneratedDeclarations(node,boxes);
        }
        catch(const std::invalid_argument&) {
          if(!warnUnsupportedGenerated)throw;
          warn("Apple UI CSS skips unsupported generated-text rule "+node.name);
          continue;
        }
        Declarations generated;
        generated.dynamic=true;generated.raw=node.children;
        sheet.rules.push_back({std::move(origin),std::move(generated),pseudo,layerOrdinal,scopes});
      }
    }
  }

  void StyleTree::compileSheet(Sheet& sheet,bool warnUnsupported) {
    if(css::hasNesting(sheet.syntax)) {
      auto expanded=css::expandNesting(sheet.syntax);
      if(!expanded)throw std::invalid_argument(expanded.error().message);
      sheet.syntax=std::move(*expanded);
    }
    css::LayerRegistry registry;
    sheet.hasMedia=detail::containsMedia(sheet.syntax);
    mediaRulesSeen_|=sheet.hasMedia;
    sheet.supports=css::compileSupportsSelection(sheet.syntax,detail::basicSupportsEnvironment());
    auto flattened=registry.appendAllMedia(sheet.syntax,sheet.supports);
    sheet.hasLayers=registry.hasLayers();
    if(flattened.size()>100000)throw std::invalid_argument("Stylesheet rule limit");
    for(std::size_t i=0;i<flattened.size();++i) {
      const auto& node=*flattened[i].rule;
      if(node.kind==css::NodeKind::AtRule&&node.name=="property") {
        detail::validateNativeRegistration(node);
        sheet.hasRegistrations=true;
        continue;
      }
      if(node.kind!=css::NodeKind::StyleRule) {
        if(warnUnsupported) {warn("Apple UI CSS skips @"+node.name);continue;}
        throw std::invalid_argument("Expected supported style rule");
      }
      std::optional<detail::CssSelector> selector;
      detail::ScopePath scopes;
      try {scopes=detail::compileScopePath(flattened[i].scopes);selector=detail::parseScopedSelector(node.name,!scopes.empty());}
      catch(const std::invalid_argument&) {
        if(!warnUnsupported)throw;
        warn("Apple UI CSS skips selector "+node.name);
      }
      if(selector)appendRules(sheet,node,std::move(*selector),flattened[i].sourceOrdinal,warnUnsupported,scopes);
    }
  }

  std::shared_ptr<const StyleTree::Sheet> StyleTree::acquire(const std::string& uri) {
    if (uri.empty()) throw std::invalid_argument("Empty stylesheet URI");
    detail::validateImageUri(uri);
    if (auto existing = cache_.find(uri); existing != cache_.end()) return existing->second;
    if (!loader_ || loading_.size() >= 128 || !loading_.insert(uri).second)
      throw std::invalid_argument("Missing loader, circular or deeply nested stylesheet: " + uri);
    try {
      auto text = loader_(uri);
      if (text.size() > 16 * 1024 * 1024) throw std::invalid_argument("Stylesheet too large");
      auto parsed = css::parse(text);
      if (!parsed) throw std::invalid_argument(uri + ": " + parsed.error().message);
      auto sheet = std::make_shared<Sheet>();
      sheet->syntax.range=parsed->range;
      for (auto& node : parsed->rules) {
        auto mark=[&](auto&& self,css::Node& item)->void {
          item.sourceUri=uri;
          for(auto& child:item.children)self(self,child);
        };
        mark(mark,node);
        if (node.kind == css::NodeKind::AtRule && node.name == "import") {
          auto spec=css::parseImport(node);
          if(!spec)throw std::invalid_argument(spec.error().message);
          auto path=reference(uri,spec->uri);
          if(spec->supports&&!css::matchesSupportsCondition(*spec->supports,detail::basicSupportsEnvironment()))continue;
          auto imported=acquire(path);
          css::appendImportedRules(sheet->syntax,node,*spec,imported->syntax);
        } else sheet->syntax.rules.push_back(std::move(node));
      }
      compileSheet(*sheet,true);
      loading_.erase(uri);
      cache_.emplace(uri, sheet);
      return sheet;
    } catch (...) { loading_.erase(uri); throw; }
  }
  void StyleTree::setDocumentStyles(const std::vector<document::StyleSheet>& sources) {
    Sheets next;
    for (const auto& source : sources) {
      if (source.linked) {
        next.emplace_back(source.value, acquire(source.value));
        continue;
      }
      document::validateRuntimeStyle(source.value,true,true);
      auto parsed = css::parse(source.value);
      if (!parsed) throw std::invalid_argument(parsed.error().message);
      auto sheet = std::make_shared<Sheet>();
      sheet->syntax=std::move(*parsed);
      compileSheet(*sheet);
      next.emplace_back("", std::move(sheet));
    }
    documentStyles_ = std::move(next);
    propertyRegistry_.reset();
  }
  bool StyleTree::append(Sheets& sheets, const std::string& uri) {
    if (std::ranges::any_of(sheets, [&](const auto& sheet) { return sheet.first == uri; })) return false;
    auto sheet = acquire(uri);
    sheets.emplace_back(uri, std::move(sheet));
    return true;
  }
  bool StyleTree::global(const std::string& uri) {
    if(!append(globals_,uri))return false;
    propertyRegistry_.reset();return true;
  }
  bool StyleTree::boundary(int handle, bool value) {
    auto& node = nodes_.at(handle);
    const bool changed = node.boundary != value || !node.scopes.empty();
    node.boundary = value;
    node.scopes.clear();
    return changed;
  }
  bool StyleTree::scoped(int handle, const std::string& uri) {
    auto& scopes=nodes_.at(handle).scopes;
    if(std::ranges::any_of(scopes,[&](const auto& value){return value.first==uri;}))return false;
    auto sheet=acquire(uri);
    if(sheet->hasRegistrations)throw std::invalid_argument("Move registered properties to a global stylesheet");
    scopes.emplace_back(uri,std::move(sheet));return true;
  }

  bool StyleTree::scopedInline(int handle, const std::string& source) {
    document::validateRuntimeStyle(source);
    auto parsed = css::parse(source);
    if (!parsed) throw std::invalid_argument(parsed.error().message);
    auto sheet = std::make_shared<Sheet>();
    sheet->syntax=std::move(*parsed);
    compileSheet(*sheet);
    nodes_.at(handle).scopes.emplace_back("", std::move(sheet));
    return true;
  }

  std::optional<Color> StyleTree::systemColor(int handle,detail::SystemColor role,const BasicCssStyle& appearance) const {
    if(forcedPalette_)return forcedPalette_->get(role);
    if(themeTokens_) {
      if(appearance.colorScheme)if(auto dark=appearance.colorScheme->usedDark(themeTokens_->dark);dark) {
        const auto& variant=*dark?darkTokens_:lightTokens_;
        if(variant)return detail::themeSystemColor(*variant,role);
      }
      return detail::themeSystemColor(*themeTokens_,role);
    }
    return systemColorLookup_?systemColorLookup_(handle,role,appearance):std::nullopt;
  }

  BasicCssStyle StyleTree::resolve(int handle, State state) const {
    return resolveImpl(handle, state);
  }

  std::optional<Color> StyleTree::nativeForeground(int id,const BasicCssStyle& resolved) const {
    if(resolved.foreground)return resolved.foreground;
    if(themeTokens_) {
      const auto& node=nodes_.at(id);
      if(resolved.colorScheme)if(auto dark=resolved.colorScheme->usedDark(themeTokens_->dark);dark) {
        const auto& variant=*dark?darkTokens_:lightTokens_;
        if(variant)return widgetTheme(*variant,node.type,selectorState(node)).foreground;
      }
      return widgetTheme(*themeTokens_,node.type,selectorState(node)).foreground;
    }
    return foregroundLookup_?foregroundLookup_(id,resolved):std::nullopt;
  }

  bool StyleTree::setForcedPaletteForTesting(std::shared_ptr<const detail::ForcedPalette> palette) {
    if(palette&&!palette->complete())return false;
    if(forcedPalette_==palette||(forcedPalette_&&palette&&*forcedPalette_==*palette))return true;
    forcedPalette_=std::move(palette);
    propertyRegistry_.reset();
    return true;
  }

  UsedStyle StyleTree::resolveUsed(int handle,State state) const {
    return resolveUsed(handle,state,resolve(handle,state));
  }

  UsedStyle StyleTree::resolveUsed(int handle,State state,const BasicCssStyle& authorStyle) const {
    UsedStyle result{authorStyle};
    if(!forcedPalette_)return result;
    const auto& node=nodes_.at(handle);
    const auto interaction=selectorState(node);
    state.disabled|=interaction.disabled;
    state.focusVisible|=interaction.focusVisible;
    state.checked|=interaction.checked;
    state.indeterminate|=interaction.indeterminate;
    using K=detail::ForcedInkKind;using A=detail::ForcedColorAdjust;using C=detail::SystemColor;
    auto& paint=result.style;
    const auto adjust=paint.forcedColorAdjust.value_or(A::Auto);
    if(adjust==A::Auto)result.sceneCanvas=forcedPalette_->get(C::Canvas);
    auto kind=K::Canvas;
    switch(node.type) {
      case Type::Button:case Type::Summary:case Type::CheckBox:case Type::RadioButton:case Type::Switch:
      case Type::FileInput:case Type::ComboBox:case Type::Select:case Type::ColorPicker:case Type::DatePicker:
        kind=K::Button;break;
      case Type::TextInput:case Type::TextArea:case Type::SpinBox:
        kind=K::Field;break;
      default:break;
    }
    const auto author=nativeForeground(handle,paint);
    const auto authorFallback=author.value_or(Color{});
    std::optional<detail::ForcedPaintColor> parentInk;
    if(node.parent&&paint.foregroundInherits)
      parentInk=resolveUsed(node.parent,selectorState(nodes_.at(node.parent))).ink;
    // The placeholder can explicitly reset the host's adjustment. Keep
    // this projection independent of the host's ordinary ink and avoid
    // manufacturing a native author color when the lookup is absent.
    auto projectHint=[&] {
      if(!detail::placeholderHost(node.type))return;
      const auto& spec=authorStyle.placeholderPresentation;
      const auto hintAdjust=spec.adjustment.value_or(adjust);
      const bool inherits=spec.specified?spec.inherits:authorStyle.placeholderFromText;
      const auto hint= inherits?author:authorStyle.placeholder;
      const auto role=inherits?authorStyle.foregroundComputedSystem:
        spec.specified?spec.role:authorStyle.placeholderComputedSystem;
      const bool preserve=hintAdjust==A::PreserveParentColor&&inherits&&result.ink;
      if(hintAdjust!=A::Auto&&!hint&&!role&&!preserve) {
        // The native default is unknown. Don't accidentally inherit a
        // forced foreground into an author-opted-out hint.
        if(inherits&&adjust==A::Auto)paint.placeholderFromText=false;
        return;
      }
      if(auto used=detail::forcedInk(*forcedPalette_,hintAdjust,hint.value_or(Color{}),role,
          K::Disabled,preserve,result.ink)) {
        paint.placeholder=used->color;
        paint.placeholderFromText=false;
      }
    };
    auto projectPseudos=[&] {
      const auto role=state.disabled?K::Disabled:kind;
      auto pseudoInk=[&](A mode,std::optional<Color> ink,std::optional<C> system,
                         K semantic,bool inherits) -> std::optional<detail::ForcedPaintColor> {
        const bool preserve=mode==A::PreserveParentColor&&inherits&&result.ink;
        if(mode!=A::Auto&&!ink&&!system&&!preserve)return {};
        return detail::forcedInk(*forcedPalette_,mode,ink.value_or(Color{}),system,
          semantic,inherits,result.ink);
      };
      for(std::size_t i=0;i<paint.generatedText.size();++i) {
        auto& generated=paint.generatedText[i];
        if(!generated.present)continue;
        const auto mode=generated.adjustment.value_or(adjust);
        const auto ink=pseudoInk(mode,generated.colorInherits?author:generated.color,
          generated.colorInherits?authorStyle.foregroundComputedSystem:generated.colorRole,role,generated.colorInherits);
        if(!ink) {
          // A native default without an sRGB conversion still belongs to
          // an opted-out pseudo. Don't inherit the forced host paint.
          result.generatedNativeInk[i]=true;
          continue;
        }
        generated.color=ink->color;
        if(generated.backgroundCurrentColor&&mode!=A::Auto)generated.background=ink->color;
        else if(generated.background||generated.backgroundCurrentColor) {
          if(auto fill=detail::forcedBackground(*forcedPalette_,mode,
              generated.background.value_or(ink->color),generated.backgroundRole,*ink,kind))
            generated.background=fill->color;
        }
      }
      if(node.type==Type::Li) {
        const auto& spec=authorStyle.markerPresentation;
        // Direct ::marker adjustment is ignored (matches Chromium).
        // Without an explicit marker color, inherit actual host ink.
        if(!spec.specified||spec.inherits) {
          if(result.ink)paint.markerColor=result.ink->color;
        } else if(auto marker=pseudoInk(adjust,authorStyle.markerColor,spec.role,role,false))
          paint.markerColor=marker->color;
      }
      if(node.type==Type::Dialog) {
        const auto& spec=authorStyle.backdropPresentation;
        const auto mode=spec.adjustment.value_or(adjust);
        const auto ink=pseudoInk(mode,spec.foregroundInherits?author:spec.foreground,
          spec.foregroundInherits?authorStyle.foregroundComputedSystem:spec.foregroundRole,
          K::Canvas,spec.foregroundInherits);
        if(!ink)return;
        if(spec.currentColor&&mode!=A::Auto)paint.backdropColor=ink->color;
        else if(authorStyle.backdropColor) {
          if(auto fill=detail::forcedBackground(*forcedPalette_,mode,*authorStyle.backdropColor,spec.role,*ink))
            paint.backdropColor=fill->color;
        } else if(mode==A::Auto) {
          // UIKit's original default alpha is .4 (102/255). The AppKit
          // bridge preserves absence of an authored scrim.
          if(auto fill=detail::forcedBackground(*forcedPalette_,mode,Color{0,0,0,102},spec.role,*ink))
            result.defaultModalBackdrop=fill->color;
        }
      }
    };
    if(adjust!=A::Auto&&!author&&!paint.foregroundComputedSystem&&
        !(adjust==A::PreserveParentColor&&paint.foregroundInherits&&parentInk)) {
      projectHint();projectPseudos();
      return result; // no native author color is known; keep the native defaults
    }
    result.ink=detail::forcedWidgetInk(*forcedPalette_,adjust,authorFallback,paint.foregroundComputedSystem,
        kind,state.disabled,paint.foregroundInherits,parentInk);
    projectHint();projectPseudos();
    if(!result.ink)return result;
    // Do not install an invented fallback foreground into an opted-out
    // native widget. Preserve absent native paint unless forcing or
    // preserving an actually inherited used parent color.
    if(adjust==A::Auto||paint.foreground||paint.foregroundComputedSystem||
        (adjust==A::PreserveParentColor&&paint.foregroundInherits&&parentInk))
      paint.foreground=result.ink->color;
    auto authorBackground=paint.background;
    if(adjust==A::Auto&&!authorBackground) {
      // An absent container/text surface stays transparent. Root scene
      // and native controls have a real surface even without author CSS.
      if(kind==K::Button||kind==K::Field)authorBackground=Color{0,0,0,255};
      else if(!node.parent||node.type==Type::Toolbar)
        // The UIKit toolbar otherwise retains its OS background in the
        // middle of the forced scene. A toolbar is a canvas surface,
        // not a button; preserve its native material outside auto mode.
        result.surface=detail::ForcedPaintColor{*forcedPalette_->get(C::Canvas),C::Canvas};
    }
    if(authorBackground) {
      if(paint.backgroundCurrentColor&&adjust!=A::Auto)result.surface=detail::ForcedPaintColor{result.ink->color,result.ink->role};
      else result.surface=detail::forcedWidgetBackground(*forcedPalette_,adjust,*authorBackground,
          paint.backgroundComputedSystem,*result.ink,kind);
    }
    if(result.surface) {
      paint.background=result.surface->color;
      // Presentation must not recompute the already projected background
      // from used foreground. The author result retains the symbolic bit.
      paint.backgroundCurrentColor=false;
    }
    // Paint only: do not introduce a border declaration, change geometry,
    // or mutate the author cascade. Native mixed/dashed/outline CSS paint
    // remains outside the current uniform-border presentation contract.
    const bool control=kind==K::Button||kind==K::Field;
    const auto borderRole=state.disabled&&control?C::GrayText:
      control?C::ButtonBorder:result.ink->role.value_or(C::CanvasText);
    for(auto& line:paint.frame.sides) {
      if(!line.width&&!line.style&&!line.color&&!line.currentColor&&!line.computedSystem)continue;
      if(line.computedSystem) {
        line.color=forcedPalette_->get(*line.computedSystem);line.currentColor=false;
      } else if(line.currentColor)line.color=result.ink->color;
      else if(adjust==A::Auto)line.color=forcedPalette_->get(borderRole);
    }
    if(adjust==A::Auto) {
      // Match the native SDL semantic roles, independently of author text
      // and the presence of a token theme. No range/value changes occur.
      const bool toggle=node.type==Type::CheckBox||node.type==Type::RadioButton||node.type==Type::Switch;
      const bool range=node.type==Type::Slider||node.type==Type::ProgressBar||node.type==Type::Meter;
      if(toggle||range) {
        const auto active=*forcedPalette_->get(state.disabled?C::GrayText:C::Highlight);
        const auto ink=*forcedPalette_->get(state.disabled?C::GrayText:C::ButtonText);
        const auto on=*forcedPalette_->get(state.disabled?C::ButtonFace:C::HighlightText);
        const bool selected=state.checked||(node.type==Type::CheckBox&&state.indeterminate);
        if(toggle)result.control=ForcedControlPaint{active,*forcedPalette_->get(C::ButtonFace),
          selected?active:ink,on,selected?on:ink};
        else result.control=ForcedControlPaint{active,*forcedPalette_->get(C::ButtonBorder),active,on,active};
      }
    }
    if(adjust==A::Auto&&(node.type==Type::ComboBox||node.type==Type::Select||node.type==Type::TextInput))
      result.choice=ForcedChoicePaint{*forcedPalette_->get(C::Field),*forcedPalette_->get(C::FieldText),
        *forcedPalette_->get(C::GrayText),*forcedPalette_->get(C::Highlight),
        *forcedPalette_->get(C::HighlightText),*forcedPalette_->get(C::ButtonBorder)};
    if(adjust==A::Auto&&(node.type==Type::SpinBox||node.type==Type::ColorPicker||node.type==Type::DatePicker))
      result.picker=ForcedPickerPaint{*forcedPalette_->get(C::Field),
        *forcedPalette_->get(state.disabled?C::GrayText:C::FieldText),
        *forcedPalette_->get(C::ButtonFace),*forcedPalette_->get(C::ButtonText),
        *forcedPalette_->get(C::GrayText),*forcedPalette_->get(C::Highlight),
        *forcedPalette_->get(C::HighlightText),state.disabled};
    if(adjust==A::Auto&&detail::placeholderHost(node.type))
      result.editor=ForcedEditorPaint{result.ink->color,*forcedPalette_->get(C::Highlight),
        *forcedPalette_->get(C::HighlightText)};
    if(adjust==A::Auto&&state.focusVisible&&!state.disabled)
      result.focusRing=forcedPalette_->get(C::Highlight);
    return result;
  }
  BasicCssStyle StyleTree::resolveImpl(int handle, State state, css::CustomProperties* out, const Node** outScope, std::optional<float>* outRootFont,detail::FontMetricProvider* outRootMetric,detail::LineMetricProvider* outRootLine,css::RegisteredProperties* outRegistrations) const {
    std::vector<const Node*> ancestors;
    std::vector<int> handles;
    for (int id = handle; id;) {
      handles.push_back(id);
      const auto& node = nodes_.at(id);
      ancestors.push_back(&node);
      id = node.parent;
    }
    BasicCssStyle result;
    css::CustomProperties properties;
    BasicCssStyle defaults;
    std::optional<float> rootFont,effectiveFont;
    detail::FontMetricProvider rootMetric,effectiveMetric;
    detail::LineMetricProvider rootLine,effectiveLine;
    // Theme is an independent lowest-priority layer. Inherited author text
    // and authored target styles still override it, regardless of specificity.
    if (themeTokens_) {
      const auto& tokens = *themeTokens_;
      const auto type = ancestors.front()->type;
      state.indeterminate=ancestors.front()->indeterminate;
      const auto a = widgetTheme(tokens, type, state);
      // The control's own drawing is native where possible. Its shared
      // foreground, border, surface and sizing defaults remain CSS-overridable.
      if (a.background.alpha) defaults.background = a.background;
      if (!ancestors.front()->parent && isSemanticContainer(type)) defaults.background = tokens.surface;
      defaults.foreground = a.foreground;
      defaults.fontSize = a.fontSize;
      if (isHeading(type)) defaults.bold = true;
      if (type == Type::Pre) defaults.family = "monospace";
      defaults.placeholder = a.placeholder;
      if (a.padding != Insets{}) { defaults.padding = a.padding; defaults.paddingSet.fill(true); }
      if (a.radius) defaults.frame.corners.fill(a.radius);
      if (a.borderWidth) {
        for (auto& side : defaults.frame.sides) {
          side.width = a.borderWidth;
          side.style = BorderStyle::Solid;
          side.color = a.border;
        }
      }
      defaults.themeIndicator = a.indicator;
      defaults.themeOnIndicator = type == Type::Switch && !state.checked ? a.indicator : a.onIndicator;
      defaults.themeTrack = a.inactiveTrack;
      if (a.minimumHeight) defaults.themeMinimumHeight = a.minimumHeight;

    }
    const Node* scope = nullptr;
    const auto media=currentMediaEnvironment();
    if(!propertyRegistry_) {
      auto registry=std::make_shared<css::PropertyRegistry>();
      const auto hasRegistration=[](const auto& value){return value.second->hasRegistrations;};
      if(std::ranges::any_of(globals_,hasRegistration)||std::ranges::any_of(documentStyles_,hasRegistration)) {
        detail::RegisteredCssReferences validation;validation.viewport={{1,1},{1,1},{1,1}};validation.colors.validation=true;
        auto compute=[&](const auto& property,std::string_view value,bool initial) {
          return detail::registeredPrimitiveValue(property,value,initial,{},validation);
        };
        for(const auto& [uri,sheet]:globals_)registry->append(sheet->syntax,compute,media,sheet->supports);
        for(const auto& [uri,sheet]:documentStyles_)registry->append(sheet->syntax,compute,media,sheet->supports);
      }
      propertyRegistry_=std::move(registry);
    }
    const auto retainedRegistry=propertyRegistry_;
    const auto& propertyRegistry=*retainedRegistry;
    const bool registered=!propertyRegistry.properties().empty();
    struct Match { detail::ScopeMatchRank rank;const Rule* rule;css::LayerRank layer; };
    std::array<std::vector<Match>,5> generatedMatches;
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
      const auto* node = *it;
      if (node->boundary) scope = node;
      std::vector<Match> matches;
      css::LayerRegistry registry;
      auto collect = [&](const Sheets& sheets, const Node* boundary=nullptr) {
        for(auto& [uri,sheet]:sheets) {
          auto ranks=detail::selectAuthorLayers(registry,sheet->syntax,sheet->hasLayers,sheet->hasMedia,media,sheet->supports);
          for(auto& rule:sheet->rules) {
            auto layer=ranks.layer(rule.layerOrdinal);if(!layer)continue;
            if(rule.pseudo!=detail::PseudoElement::None&&
               (node!=ancestors.front()||!detail::presentationHost(rule.pseudo,node->type)))continue;
            const bool scoped=!rule.scopes.empty();
            std::optional<detail::ScopeMatchRank> rank;
            if(boundary||scoped||rule.selector.requiresTree()) {
              rank=detail::matchScopedRule(rule.selector,rule.scopes,node,detail::retainedSelectorLookup(
                [this,siblings=scoped||rule.selector.hasSiblingCombinators(),structure=scoped||rule.selector.hasStructuralTests(),attributes=scoped||rule.selector.hasAttributeTests(),functional=scoped||rule.selector.hasFunctionalTests()](detail::SelectorKey key) {
                  return selectorNode(*static_cast<const Node*>(key),siblings,structure,attributes,functional);
                },(scoped||rule.selector.hasFunctionalTests())?detail::RichProvider([](detail::SelectorKey key)->const core::RichText*{
                  const auto& rich=static_cast<const Node*>(key)->rich;return rich?&*rich:nullptr;
                }):detail::RichProvider{},[this](detail::SelectorKey key){return inlineInteraction(*static_cast<const Node*>(key));}),boundary);
            } else if(auto specificity=rule.selector.matchingRank(node->type,node->id,node->classes,!node->parent,selectorState(*node),boundary?node==boundary:!node->parent))
              rank=detail::ScopeMatchRank{*specificity};
            if(rank) {
              Match match{*rank,&rule,std::move(*layer)};
              if(rule.pseudo==detail::PseudoElement::None)matches.push_back(std::move(match));
              else generatedMatches[detail::presentationIndex(rule.pseudo)].push_back(std::move(match));
            }
          }
        }
      };
      collect(globals_);
      collect(documentStyles_);
      if (scope) collect(scope->scopes,scope);
      std::ranges::stable_sort(matches, {}, &Match::rank);
      struct Ordered { const BasicCssStyle* simple{};const css::Node* node{};css::LayerRank layer;bool inlineStyle{}; };
      std::vector<Ordered> ordered;
      auto append=[&](const Declarations& group,const css::LayerRank& layer,bool inlined) {
        if(!group.dynamic)ordered.push_back({.simple=&group.simple,.layer=layer,.inlineStyle=inlined});
        else for(const auto& declaration:group.raw)ordered.push_back({.node=&declaration,.layer=layer,.inlineStyle=inlined});
      };
      for(const auto& match:matches)append(match.rule->declarations,match.layer,false);
      append(node->local,{},true);
      detail::orderAuthorDeclarations(ordered);
      const auto environment=detail::cssEnvironment(viewport_);
      BasicCssStyle parent = std::move(result), inherited;
      inherited.inheritText(parent);
      inherited.foregroundInherits=bool(inherited.foreground||inherited.foregroundCurrentColor||
        inherited.foregroundSystem||inherited.foregroundExpression);
      result = node == ancestors.front() ? defaults : BasicCssStyle{};
      result.inheritText(inherited);
      result.foregroundInherits=inherited.foregroundInherits;
      if (isList(node->type)) result.listStyleType = node->type == Type::Ol ? ListStyle::Decimal : ListStyle::Disc;
      if (node->direction) result.direction = node->direction;
      const float defaultFont=themeTokens_?widgetTheme(*themeTokens_,node->type).fontSize:
        node->nativeFontSize.value_or(nativeDefaultFontSize_);
      const float parentFont=effectiveFont.value_or(defaultFont);
      const int currentHandle=handles[size_t(std::distance(it,ancestors.rend())-1)];
      const auto lookup=fontMetricLookup_;
      const auto initialMetric=detail::lazyFontMetrics([lookup,currentHandle,defaultFont] {
        return lookup?lookup(currentHandle,{},defaultFont):detail::cssFontMetrics({},defaultFont);
      });
      const auto parentMetric=effectiveMetric?effectiveMetric:initialMetric;
      const auto rootForFontMetric=rootMetric?rootMetric:initialMetric;
      const auto initialLine=detail::lazyLineMetric({},defaultFont,initialMetric);
      const auto parentLine=effectiveLine?effectiveLine:initialLine;
      const auto rootForFontLine=rootLine?rootLine:initialLine;
      std::optional<detail::RegisteredTypographyResult> typed;
      if(registered&&!propertyRegistry.properties().empty()) {
        detail::RegisteredTypographyInput input{.origin=result,.inherited=inherited,.parent=parent,
          .defaultFont=defaultFont,.parentFont=parentFont,.rootFont=rootFont,.viewport=viewport_,
          .parentMetrics=parentMetric,.rootMetrics=rootMetric,.parentLine=parentLine,.rootLine=rootLine,
          .measure=[lookup,currentHandle](const BasicCssStyle& face,float size) {
            return detail::lazyFontMetrics([lookup,currentHandle,face,size] {
              return lookup&&size>0?lookup(currentHandle,face,size):detail::cssFontMetrics({},size);
            });
          },.preferredDark=preferredDark(),.systemColorsForScheme=[this,currentHandle](detail::SystemColor role,std::optional<detail::ColorScheme> scheme) {
            BasicCssStyle appearance;appearance.colorScheme=scheme;return systemColor(currentHandle,role,appearance);
          }};
        typed=detail::registeredTypography(ordered,properties,propertyRegistry.properties(),input,[](const Ordered& d){return d.simple;});
        properties=std::move(typed->variables);
      } else properties=detail::computeLayerVariables(ordered,properties,environment);
      const bool rollback=detail::hasComputedLayerRollback(ordered,properties,environment);
      const auto authorBase = result;
      auto valueOf=[&](const css::Node& d) {
        return css::hasSubstitution(d.value)?css::substituteFunctions(d.value,properties,environment):std::optional(d.value);
      };
      auto computedDirection = result;
      detail::applyLayerCascade(computedDirection,authorBase,ordered,rollback,[&](auto& state,const auto& declaration,const auto& lower) {
        if(!declaration.node||declaration.node->name!="direction")return;
        const auto& d=*declaration.node;
        auto value=valueOf(d);
        const bool layerReset=value&&detail::layerRollbackKeyword(*value);
        if(layerReset)value="revert";
        detail::applyComputedBasicDeclaration(state,inherited,parent,d,std::move(value),layerReset?&lower:&authorBase);
      });
      auto resolvedDirection=computedDirection.direction.value_or(direction_);
      const auto fontSize=typed?typed->fontSize:detail::cascadeFontSize(ordered,properties,rollback,result.fontSize,
        parentFont,rootFont.value_or(defaultFont),[](const Ordered& d){return d.simple;},viewport_,parentMetric,rootForFontMetric,parentLine,rootForFontLine);
      effectiveFont=typed?typed->effectiveFont:fontSize.value_or(defaultFont);
      if(!rootFont)rootFont=effectiveFont;
      auto face=typed?typed->face:detail::cascadeFontAppearance(ordered,properties,rollback,result,inherited,parent,
        [](const Ordered& d){return d.simple;},environment);
      const auto size=*effectiveFont;
      effectiveMetric=typed?typed->metrics:detail::lazyFontMetrics([lookup,currentHandle,face,size] {
        return lookup&&size>0?lookup(currentHandle,face,size):detail::cssFontMetrics({},size);
      });
      if(!rootMetric)rootMetric=effectiveMetric;
      detail::FontLengthReferences fonts{parentFont,rootFont,effectiveFont,viewport_,parentMetric,rootMetric,effectiveMetric,parentLine,rootForFontLine,{}};
      auto line=typed?typed->lineHeight:detail::cascadeLineHeight(ordered,properties,rollback,result.lineHeight,parent.lineHeight,
        [](const Ordered& d){return d.simple;},fonts);
      effectiveLine=typed?typed->line:detail::lazyLineMetric(line,effectiveFont,effectiveMetric);
      if(!rootLine)rootLine=effectiveLine;
      fonts.elementLine=effectiveLine;fonts.rootLine=rootLine;
      const auto finalScheme=typed?typed->scheme:detail::cascadeColorScheme(ordered,properties,rollback,result,inherited,parent,
        [](const Ordered& d){return d.simple;},environment);
      const bool preferred=preferredDark();
      fonts.darkScheme=finalScheme?finalScheme->usedDark(preferred).value_or(preferred):preferred;
      detail::applyLayerCascade(result,authorBase,ordered,rollback,[&](auto& state,const auto& declaration,const auto& lower) {
        if(declaration.simple){state.merge(*declaration.simple);return;}
        const auto& d=*declaration.node;
        if(css::customPropertyName(d.name)||d.name=="font-size"||d.name=="line-height")return;
        auto value=valueOf(d);
        const bool layerReset=value&&detail::layerRollbackKeyword(*value);
        if(layerReset)value="revert";
        const auto* base=layerReset?&lower:&authorBase;
        if(detail::logicalDeclaration(d.name))
          detail::applyLogicalDeclaration(state,inherited,parent,d,std::move(value),resolvedDirection,base,fonts);
        else if(layerReset||css::hasSubstitution(d.value)||d.name=="direction"||detail::cssWideValue(d.value)||detail::hasContextualValue(d.value))
          detail::applyComputedBasicDeclaration(state,inherited,parent,d,std::move(value),base,fonts);
        else detail::applyBasicDeclaration(state,d,fonts);
      });
      result.fontSize=fontSize;result.lineHeight=line;
      if(typed) {
        result.family=face.family;result.bold=face.bold;result.italic=face.italic;result.colorScheme=finalScheme;
      }
      result.resolveSystemColors([&](detail::SystemColor role){return systemColor(currentHandle,role,result);});
      if(result.foregroundCurrentColor) {
        // With no explicit author foreground, ask the actual host or
        // selected token theme for the inherited used color.
        result.foreground=node->parent?nativeForeground(node->parent,parent):nativeForeground(currentHandle,result);
        result.foregroundComputedSystem=parent.foregroundComputedSystem;
        result.foregroundValue=node->parent&&parent.foregroundValue?parent.foregroundValue:
          detail::computedSrgb(result.foreground);
      }
      // A computed currentColor is still a symbolic CSS value; retain
      // the exact effective foreground for all contextual presentation
      // colors at this ancestor before applying the next element.
      if(result.foregroundExpression) {
        const auto parentInk=node->parent?(parent.foregroundValue?parent.foregroundValue:
          detail::computedSrgb(nativeForeground(node->parent,parent))):
          detail::computedSrgb(nativeForeground(currentHandle,result));
        result.resolveForegroundExpression(parentInk);
      }
      if(result.needsContextColors())
        result.resolveContextColors(result.foregroundValue?result.foregroundValue:
          detail::computedSrgb(nativeForeground(currentHandle,result)));
    }
    // Keep the symbolic background through ancestor computation; resolve
    // only the requested target for painting with its final foreground.
    if(result.backgroundCurrentColor) {
      result.background=nativeForeground(handle,result);
      result.backgroundValue=result.foregroundValue?result.foregroundValue:detail::computedSrgb(result.background);
    }
    for(size_t i=0;i<generatedMatches.size();++i) {
      auto& rules=generatedMatches[i];
      if(rules.empty())continue;
      std::ranges::stable_sort(rules,{},&Match::rank);
      std::vector<detail::RankedCssNode> ranked;
      for(const auto& match:rules)
        for(const auto& declaration:match.rule->declarations.raw)ranked.push_back({&declaration,match.layer});
      detail::orderAuthorDeclarations(ranked);
      const auto& declarations=ranked;
      auto initialStyle=result;initialStyle.foreground.reset();initialStyle.foregroundValue.reset();initialStyle.foregroundComputedSystem.reset();initialStyle.foregroundExpression={};initialStyle.foregroundCurrentColor=false;
      const auto initialForeground=nativeForeground(handle,initialStyle);
      const auto resolveSystem=[&](detail::SystemColor role){return systemColor(handle,role,result);};
      detail::FontLengthReferences pseudoFonts{effectiveFont,rootFont,effectiveFont,viewport_,effectiveMetric,rootMetric,effectiveMetric,effectiveLine,rootLine,effectiveLine};
      const bool preferred=preferredDark();
      pseudoFonts.darkScheme=result.colorScheme?result.colorScheme->usedDark(preferred).value_or(preferred):preferred;
      if(i==2) {
        const auto color=detail::resolvePseudoColor(declarations,properties,viewport_,initialForeground,resolveSystem,pseudoFonts,
          result.foregroundValue?result.foregroundValue:detail::computedSrgb(nativeForeground(handle,result)),propertyRegistry.properties());
        result.placeholderPresentation=color;
        if(color.specified) {
          result.placeholder=color.color;
          result.placeholderFromText=!color.color;
          result.placeholderValue=color.colorValue?color.colorValue:
            result.foregroundValue?result.foregroundValue:detail::computedSrgb(nativeForeground(handle,result));
        }
      } else if(i==3) {
        const auto color=detail::resolvePseudoColor(declarations,properties,viewport_,initialForeground,resolveSystem,pseudoFonts,
          result.foregroundValue?result.foregroundValue:detail::computedSrgb(nativeForeground(handle,result)),propertyRegistry.properties());
        result.markerPresentation=color;
        // Chromium ignores direct forced-color-adjust on ::marker.
        result.markerPresentation.adjustment.reset();
        if(color.specified) {
          result.markerColor=color.color;
          result.markerColorValue=color.colorValue?color.colorValue:
            result.foregroundValue?result.foregroundValue:detail::computedSrgb(nativeForeground(handle,result));
        }
      } else if(i==4) {
        auto origin=result;
        if(!origin.foreground)origin.foreground=nativeForeground(handle,result);
        if(!origin.background)origin.background=Color{0,0,0,0};
        const auto backdrop=detail::resolveBackdropColor(declarations,properties,origin,viewport_,initialForeground,resolveSystem,pseudoFonts,propertyRegistry.properties());
        result.backdropColor=backdrop.color;result.backdropColorValue=backdrop.colorValue;result.backdropPresentation=backdrop;
      } else {
        auto origin=result;
        // An absent background is transparent and an unset edge is zero
        // for the retained Apple semantic panel. Normalize omitted corners
        // so an explicit inherit preserves uniform radius.
        if(!origin.background)origin.background=Color{0,0,0,0};
        if(!origin.foreground)origin.foreground=nativeForeground(handle,result);
        origin.padding=result.padding.value_or(Insets{});origin.paddingSet.fill(true);
        origin.direction=result.direction.value_or(direction_);
        for(auto& corner:origin.frame.corners)if(!corner)corner=0.f;
        result.generatedText[i]=detail::resolveGeneratedText(declarations,properties,origin,pseudoFonts,initialForeground,resolveSystem,propertyRegistry.properties());
      }
    }
    if (out) *out = properties;
    if(outRegistrations)*outRegistrations=propertyRegistry.properties();
    if (outScope) *outScope = scope;
    if (outRootFont) *outRootFont = rootFont;
    if (outRootMetric) *outRootMetric=rootMetric;
    if(outRootLine)*outRootLine=rootLine;
    result.textDirection = result.direction;
    result.direction = result.direction.value_or(direction_);
    return result;
  }
  core::InlineStyle StyleTree::richInitial(int handle) const {
    auto paragraph = resolve(handle);
    core::InlineStyle initial;
    if(paragraph.fontSize==0.f)initial.fontSize=0.f;
    initial.underline = paragraph.underline.value_or(false);
    initial.strike = paragraph.strike.value_or(false);
    return initial;
  }

  core::InlineStyle StyleTree::richUsedInitial(int handle) const {
    auto initial=richInitial(handle);
    // Unwrapped root text has no resolver callback. Give only the output
    // run the used host ink; author inheritance is stored separately.
    if(forcedPalette_)if(auto ink=resolveUsed(handle).ink)
      initial.foreground=detail::inlineColor(ink->color);
    return initial;
  }

  core::RichText::Resolver StyleTree::richResolver(int handle, detail::RichFontBase base, const core::RichText& rich,
    std::shared_ptr<detail::RichColorStates> colors,bool usedPaint) const {
    css::CustomProperties properties;
    css::RegisteredProperties registrations;
    const Node* scope = nullptr;
    auto paragraph = resolveImpl(handle, {}, &properties, &scope, &base.rootSize,&base.rootMetric,&base.rootLine,&registrations);
    if(paragraph.fontSize==0.f)base.size=0;
    base.lineHeight=paragraph.lineHeight;
    const auto& node=nodes_.at(handle);
    if(themeTokens_)base.initialForeground=widgetTheme(*themeTokens_,node.type,selectorState(node)).foreground;
    else if(foregroundLookup_)base.initialForeground=foregroundLookup_(handle,paragraph);
    base.effectiveForeground=paragraph.foreground?paragraph.foreground:base.initialForeground;
    if(!base.effectiveForeground&&base.foreground)base.effectiveForeground=detail::graphicsColor(*base.foreground);
    base.background=paragraph.background;
    base.foregroundValue=paragraph.foregroundValue?paragraph.foregroundValue:detail::computedSrgb(base.effectiveForeground);
    base.backgroundValue=paragraph.backgroundValue?paragraph.backgroundValue:detail::computedSrgb(base.background);
    base.backgroundExpression=paragraph.backgroundExpression;
    base.backgroundCurrentColor=paragraph.backgroundCurrentColor;
    base.systemColors=[this,handle,paragraph](detail::SystemColor role){return systemColor(handle,role,paragraph);};
    base.colorScheme=paragraph.colorScheme;base.preferredDark=preferredDark();
    base.forcedColorAdjust=paragraph.forcedColorAdjust;
    auto palette=usedPaint?forcedPalette_:nullptr;
    if(palette) {
      // Read author/native defaults, not the already-recolored native
      // attributed string. The CSS author token/value remains untouched.
      base.forcedPalette=palette.get();
      auto initial=paragraph;
      initial.foreground.reset();
      base.initialForeground=nativeForeground(handle,initial);
      base.effectiveForeground=nativeForeground(handle,paragraph);
      if(!base.effectiveForeground&&base.foreground)base.effectiveForeground=detail::graphicsColor(*base.foreground);
      base.foregroundValue=paragraph.foregroundValue?paragraph.foregroundValue:detail::computedSrgb(base.effectiveForeground);
      base.foregroundRole=paragraph.foregroundComputedSystem;
      base.backgroundRole=paragraph.backgroundComputedSystem;
      base.hostUsedInk=resolveUsed(handle,{},paragraph).ink;
      if(node.type==Type::Button||node.type==Type::Summary)base.hostInkKind=detail::ForcedInkKind::Button;
      if(selectorState(node).disabled)base.hostInkKind=detail::ForcedInkKind::Disabled;
    }
    base.systemColorsForScheme=[this,handle,paragraph](detail::SystemColor role,std::optional<detail::ColorScheme> scheme) {
      auto appearance=paragraph;appearance.colorScheme=scheme;
      return systemColor(handle,role,appearance);
    };
    if(palette) {
      // Both author system-keyword resolution and used paint consume the
      // same retained palette snapshot for this attributed string.
      base.systemColors=[palette](detail::SystemColor role){return palette->get(role);};
      base.systemColorsForScheme=[palette](detail::SystemColor role,std::optional<detail::ColorScheme>) {
        return palette->get(role);
      };
    }
    auto lookupMetric=fontMetricLookup_;
    if(!base.measure)base.measure=[lookupMetric,handle](const text::FontDescriptor& font) {
      BasicCssStyle face; if(!font.family.empty())face.family=font.family;
      face.bold=font.bold;face.italic=font.italic;face.fontSize=font.size;
      return lookupMetric&&font.size>0?lookupMetric(handle,face,font.size):detail::cssFontMetrics({},font.size);
    };
    base.viewport=viewport_;
    base.underline = paragraph.underline.value_or(false);
    base.strike = paragraph.strike.value_or(false);
    Sheets layers = globals_;
    layers.insert(layers.end(), documentStyles_.begin(), documentStyles_.end());
    auto globalSheets=layers.size();
    if (scope) layers.insert(layers.end(),scope->scopes.begin(),scope->scopes.end());
    auto lookup=detail::richSelectorLookup(rich,&nodes_.at(handle),[this](detail::SelectorKey key) {
      return selectorNode(*static_cast<const Node*>(key));
    },[](detail::SelectorKey key)->const core::RichText*{
      const auto& rich=static_cast<const Node*>(key)->rich;return rich?&*rich:nullptr;
    },[this](detail::SelectorKey key){return inlineInteraction(*static_cast<const Node*>(key));});
    const auto media=currentMediaEnvironment();
    css::LayerRegistry richRegistry;
    std::vector<detail::ActiveAuthorLayers> richRanks;
    for(const auto& [uri,sheet]:layers)
      richRanks.push_back(detail::selectAuthorLayers(richRegistry,sheet->syntax,sheet->hasLayers,sheet->hasMedia,media,sheet->supports));
    auto collect=[layers=std::move(layers),ranks=std::move(richRanks),lookup=std::move(lookup),globalSheets,scope](const core::RichText::Node& node) {
      struct RichMatch { detail::ScopeMatchRank rank;const Rule* rule;css::LayerRank layer; };
      std::vector<RichMatch> matches;
      for(size_t i=0;i<layers.size();++i)
        for(const auto& rule:layers[i].second->rules) {
          if(rule.pseudo!=detail::PseudoElement::None)continue;
          auto layer=ranks[i].layer(rule.layerOrdinal);if(!layer)continue;
          auto rank=detail::matchScopedRule(rule.selector,rule.scopes,&node,lookup,i<globalSheets?nullptr:scope);
          if(rank)matches.push_back({*rank,&rule,std::move(*layer)});
        }
      std::ranges::stable_sort(matches, {}, &RichMatch::rank);
      std::vector<detail::RankedCssNode> declarations;
      for (const auto& match:matches)
        for (const auto& d:match.rule->declarations.raw)declarations.push_back({&d,match.layer});
      detail::orderAuthorDeclarations(declarations);
      return declarations;
    };
    auto resolver=detail::richCssResolver(std::move(base), std::move(properties), std::move(collect),std::move(colors),std::move(registrations));
    if(!palette)return resolver;
    // Keep the palette alive for the lifetime of the returned resolver.
    return [palette=std::move(palette),resolver=std::move(resolver)](const auto& node,const auto* ancestor,
        const auto& inherited,const auto& semantic) {return resolver(node,ancestor,inherited,semantic);};
  }
}
