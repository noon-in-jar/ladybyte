#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui.h>
#include "bridge.h"

#include <unordered_map>
#include <unordered_set>

namespace ladybyte::ui::declarative {
  namespace {
    using portable_detail::apply;
    bool busy = false;

    struct Node {
        detail::Branch branch;
        std::shared_ptr<detail::Dependency> token;
        Description::Render render;
        Description spec;
        int id{};
        // Destroy retained children before the widget they borrow as parent.
        std::unique_ptr<ui::Element> widget;
        std::vector<std::unique_ptr<Node>> children;
        ui::TextInput* textControl{};
        ui::RangeControl* rangeControl{};
        ui::Toggle* toggle{};
        ui::ComboBox* choice{};
        core::EventConnection overlayOpened, overlayClosed;
        std::optional<bool> lastOpen,pendingOpen;
        core::EventConnection disclosureChanged, clicked, textChanged, submitted, checkedChanged, selectionChanged, spinChanged, linkActivated, formSubmitted, formRejected, formReset;
        std::optional<std::string> lastStringValue;
        std::optional<double> lastRangeValue;
        std::optional<bool> lastChecked, lastDefaultChecked, lastIndeterminate, lastDisclosureOpen;
        std::optional<int> lastSelection;
        std::optional<ui::Color> lastColor;
        std::optional<std::chrono::year_month_day> lastDate;
        core::EventConnection colorChanged, dateChanged, fileChanged, fileCancelled, fileFailed;
        core::EventConnection pointerDown, pointerMove, pointerUp, canvasInput;

        Node(Description value, detail::Branch* parent)
          : branch{parent},
            spec(std::move(value)) {
          if (spec.instantiate) {
            render = spec.instantiate();
            spec.instantiate = {};
          } else {
            if (!spec.kind) throw std::invalid_argument("Missing widget type");
            switch (*spec.kind) {
              case Type::Details: widget=std::make_unique<ui::Details>(); break;
              case Type::Summary: widget=std::make_unique<ui::Summary>(); break;
              case Type::Panel: widget = std::make_unique<ui::Panel>(); break;
              case Type::Div: widget = std::make_unique<ui::Div>(); break;
              case Type::Span: widget = std::make_unique<ui::Span>(); break;
              case Type::Address: widget = std::make_unique<ui::Address>(); break;
              case Type::Article: widget = std::make_unique<ui::Article>(); break;
              case Type::Aside: widget = std::make_unique<ui::Aside>(); break;
              case Type::Footer: widget = std::make_unique<ui::Footer>(); break;
              case Type::Header: widget = std::make_unique<ui::Header>(); break;
              case Type::Hgroup: widget = std::make_unique<ui::Hgroup>(); break;
              case Type::Main: widget = std::make_unique<ui::Main>(); break;
              case Type::Nav: widget = std::make_unique<ui::Nav>(); break;
              case Type::Section: widget = std::make_unique<ui::Section>(); break;
              case Type::Search: widget = std::make_unique<ui::Search>(); break;
              case Type::Figure: widget = std::make_unique<ui::Figure>(); break;
              case Type::Figcaption: widget = std::make_unique<ui::Figcaption>(); break;
              case Type::Window: widget = std::make_unique<ui::Window>(); break;
              case Type::Body: widget = std::make_unique<ui::Body>(); break;
              case Type::Ul: widget = std::make_unique<ui::Ul>(); break;
              case Type::Ol: widget = std::make_unique<ui::Ol>(); break;
              case Type::Li: widget = std::make_unique<ui::Li>(); break;
              case Type::ListMenu: widget = std::make_unique<ui::ListMenu>(); break;
              case Type::Dl: widget = std::make_unique<ui::Dl>(); break;
              case Type::Dt: widget = std::make_unique<ui::Dt>(); break;
              case Type::Dd: widget = std::make_unique<ui::Dd>(); break;
              case Type::Portal: widget = std::make_unique<ui::Portal>(); break;
              case Type::Popup: widget = std::make_unique<ui::Popup>(); break;
              case Type::Dialog: widget = std::make_unique<ui::Dialog>(); break;
              case Type::Table: widget = std::make_unique<ui::Table>(); break;
              case Type::Caption: widget = std::make_unique<ui::Caption>(); break;
              case Type::Colgroup: widget = std::make_unique<ui::Colgroup>(); break;
              case Type::Col: widget = std::make_unique<ui::Col>(); break;
              case Type::Thead: widget = std::make_unique<ui::Thead>(); break;
              case Type::Tbody: widget = std::make_unique<ui::Tbody>(); break;
              case Type::Tfoot: widget = std::make_unique<ui::Tfoot>(); break;
              case Type::Tr: widget = std::make_unique<ui::Tr>(); break;
              case Type::Th: widget = std::make_unique<ui::Th>(); break;
              case Type::Td: widget = std::make_unique<ui::Td>(); break;
              case Type::Form: widget = std::make_unique<ui::Form>(); break;
              case Type::Fieldset: widget = std::make_unique<ui::Fieldset>(); break;
              case Type::Legend: widget = std::make_unique<ui::Legend>(); break;
              case Type::Output: widget = std::make_unique<ui::Output>(); break;
              case Type::Meter: widget = std::make_unique<ui::Meter>(); break;
              case Type::H1: widget = std::make_unique<ui::H1>(); break;
              case Type::H2: widget = std::make_unique<ui::H2>(); break;
              case Type::H3: widget = std::make_unique<ui::H3>(); break;
              case Type::H4: widget = std::make_unique<ui::H4>(); break;
              case Type::H5: widget = std::make_unique<ui::H5>(); break;
              case Type::H6: widget = std::make_unique<ui::H6>(); break;
              case Type::P: widget = std::make_unique<ui::P>(); break;
              case Type::Pre: widget = std::make_unique<ui::Pre>(); break;
              case Type::Blockquote: widget = std::make_unique<ui::Blockquote>(); break;
              case Type::Br: widget = std::make_unique<ui::Br>(); break;
              case Type::Hr: widget = std::make_unique<ui::Hr>(); break;
              case Type::Label: widget = std::make_unique<ui::Label>(); break;
              case Type::Button: widget = std::make_unique<ui::Button>(""); break;
              case Type::CheckBox: widget = std::make_unique<ui::CheckBox>(); break;
              case Type::RadioButton: widget = std::make_unique<ui::RadioButton>(); break;
              case Type::ComboBox: widget = std::make_unique<ui::ComboBox>(); break;
              case Type::Select: widget = std::make_unique<ui::Select>(); break;
              case Type::Switch: widget = std::make_unique<ui::Switch>(); break;
              case Type::Image: widget = std::make_unique<ui::Image>(); break;
              case Type::Picture: widget = std::make_unique<ui::Picture>(); break;
              case Type::Canvas: widget = std::make_unique<ui::Canvas>(); break;
              case Type::FileInput: widget = std::make_unique<ui::FileInput>(); break;
              case Type::ColorPicker: widget = std::make_unique<ui::ColorPicker>(); break;
              case Type::DatePicker: widget = std::make_unique<ui::DatePicker>(); break;
              case Type::TextArea: widget = std::make_unique<ui::TextArea>(); break;
              case Type::TextInput: widget = std::make_unique<ui::TextInput>(); break;
              case Type::Toolbar: widget = std::make_unique<ui::Toolbar>(); break;
              case Type::Slider: widget = std::make_unique<ui::Slider>(); break;
              case Type::SpinBox: widget = std::make_unique<ui::SpinBox>(); break;
              case Type::Separator: widget = std::make_unique<ui::Separator>(); break;
              case Type::ProgressBar: widget = std::make_unique<ui::ProgressBar>(); break;
              default: throw std::invalid_argument("Widget is not implemented by the portable UI");
            }
            // All supported descriptions own actual retained widgets in
            // the common element/event registry.
            id = portable_detail::mountDeclarativeWidget(*widget);
            if (dynamic_cast<ui::Popup*>(widget.get())) {
              overlayOpened=widget->events.subscribe<Opened>([this](const Opened& e){ for(auto& callback:spec.opened) callback(e);});
              overlayClosed=widget->events.subscribe<Closed>([this](const Closed& e){ for(auto& callback:spec.closed) callback(e);});
            }
            textControl = dynamic_cast<ui::TextInput*>(widget.get());
            rangeControl = dynamic_cast<ui::RangeControl*>(widget.get());
            toggle = dynamic_cast<ui::Toggle*>(widget.get());
            choice = dynamic_cast<ui::ComboBox*>(widget.get());
            if (*spec.kind == Type::Label || isSemanticText(*spec.kind)) {
              linkActivated = widget->events.subscribe<LinkActivated>([this](const LinkActivated& event) {
                for (auto& callback : spec.linkActivations) callback(event);
              });
            }
            if (*spec.kind == Type::Details) {
              disclosureChanged=widget->events.subscribe<DisclosureChanged>([this](const DisclosureChanged& e){
                for(auto& callback:spec.disclosureChanges) callback(e);
              });
            }
            if (*spec.kind == Type::Form) {
              formSubmitted = widget->events.subscribe<FormSubmitted>([this](const FormSubmitted& event) {
                for (auto& callback : spec.formSubmissions) callback(event);
              });
              formRejected = widget->events.subscribe<FormInvalid>([this](const FormInvalid& event) {
                for (auto& callback : spec.formInvalid) callback(event);
              });
              formReset = widget->events.subscribe<FormReset>([this](const FormReset& event) {
                for (auto& callback : spec.formResets) callback(event);
              });
            }
            if (choice) {
              selectionChanged = choice->events.subscribe<SelectionChanged>([this](const SelectionChanged& e) {
                for (auto& callback : spec.selectionChanges) callback(e);
              });
            }
            if (toggle) {
              checkedChanged = toggle->events.subscribe<CheckedChanged>([this](const CheckedChanged& e) {
                for (auto& callback : spec.checkedChanges) callback(e);
              });
            }
            if (auto* button = dynamic_cast<ui::Button*>(widget.get())) {
              clicked = button->clicked.subscribe<Clicked>([this](const Clicked& event) {
                if (spec.click) spec.click(event);
              });
            }
            if (textControl) {
              textChanged = textControl->events.subscribe<TextChanged>([this](const TextChanged& event) {
                for (auto& callback : spec.textChanges) callback(event);
              });
              submitted = textControl->events.subscribe<Submitted>([this](const Submitted& event) {
                for (auto& callback : spec.submissions) callback(event);
              });
            }
            if (*spec.kind == Type::Canvas) {
              pointerDown=widget->events.subscribe<PointerDown>([this](const auto& e){ for(auto& cb:spec.pointerDown) cb(e); });
              pointerMove=widget->events.subscribe<PointerMove>([this](const auto& e){ for(auto& cb:spec.pointerMove) cb(e); });
              pointerUp=widget->events.subscribe<PointerUp>([this](const auto& e){ for(auto& cb:spec.pointerUp) cb(e); });
              canvasInput=widget->events.subscribe<Input>([this](const auto& e){ for(auto& cb:spec.canvasInputs) cb(e); });
            }
            if (auto* file = dynamic_cast<ui::FileInput*>(widget.get())) {
              fileChanged=file->events.subscribe<FilesChanged>([this](const auto& e){ for(auto& cb:spec.fileChanges)cb(e); });
              fileCancelled=file->events.subscribe<FileSelectionCancelled>([this](const auto& e){ for(auto& cb:spec.fileCancels)cb(e); });
              fileFailed=file->events.subscribe<FileSelectionFailed>([this](const auto& e){ for(auto& cb:spec.fileErrors)cb(e); });
            }
            if (auto* picker = dynamic_cast<ui::ColorPicker*>(widget.get())) {
              colorChanged = picker->events.subscribe<ColorChanged>([this](const ColorChanged& e) {
                for (auto& callback : spec.colorChanges) callback(e);
              });
            }
            if (auto* picker = dynamic_cast<ui::DatePicker*>(widget.get())) {
              dateChanged = picker->events.subscribe<DateChanged>([this](const DateChanged& e) {
                for (auto& callback : spec.dateChanges) callback(e);
              });
            }
            if (auto* spin = dynamic_cast<ui::SpinBox*>(widget.get())) {
              spinChanged = spin->events.subscribe<ValueChanged>([this](const ValueChanged& e) {
                for (auto& callback : spec.spinChanges) callback(e);
              });
            }
            if (auto* slider = dynamic_cast<ui::Slider*>(widget.get())) {
              portable_detail::observeSlider(*slider, [this](int event, const ValueChanged& value) {
                auto& fn = event == 1 && spec.input ? spec.input : spec.change;
                if (fn && (event != 3 || spec.input)) fn(value);
              });
            }
          }
        }

        ~Node() {
          if (widget && spec.referenceSlot && *spec.referenceSlot==widget.get()) *spec.referenceSlot=nullptr;
        }
        ui::Element& element() const {
          return widget ? *widget : children.at(0)->element();
        }

        void reconcile(std::vector<Description> values) {
          std::unordered_map<std::string, size_t> keyed;
          for (size_t i = 0; i < children.size(); ++i) {
            if (auto& key = children[i]->spec.identity) {
              keyed.emplace(*key, i);
            }
          }
          std::unordered_set<std::string> seen;
          decltype(children) next;
          for (auto& value : values) {
            auto index = next.size();
            if (auto& key = value.identity) {
              if (!seen.insert(*key).second) {
                throw std::invalid_argument(std::string(value.location.file_name()) + ":"
                  + std::to_string(value.location.line()) + ": Duplicate sibling key: " + *key);
              }
              index = keyed.contains(*key) ? keyed.at(*key) : children.size();
            }
            std::unique_ptr<Node> item;
            bool changed = true;
            std::optional<Description> previous;
            if (index < children.size() && children[index]
              && children[index]->spec.type == value.type
              && children[index]->spec.identity == value.identity) {
              item = std::move(children[index]);
              // Constructor arguments belong to the initial mount. A retained
              // component renders again only when a dependency invalidates it.
              if (item->render) {
                changed = false;
              } else {
                previous.emplace(std::move(item->spec));
                item->spec = std::move(value);
              }
            } else {
              item = std::make_unique<Node>(std::move(value), &branch);
            }
            item->refresh(changed, previous ? &*previous : nullptr);
            next.push_back(std::move(item));
          }
          children = std::move(next);
        }

        void properties() {
          auto& d = spec;
          if(dynamic_cast<ui::Popup*>(widget.get())) {
            if(d.readOpen)pendingOpen=d.readOpen();else if(lastOpen)pendingOpen=false;
          }
          const bool visible = !d.readVisible || d.readVisible();
          const bool enabled = !d.readEnabled || d.readEnabled();
          if (!dynamic_cast<ui::Popup*>(widget.get()) || d.readVisible) widget->setVisible(visible);
          widget->setEnabled(enabled);
          if(auto* details=dynamic_cast<ui::Details*>(widget.get())) {
            if(d.readDisclosureOpen) {
              const auto value=d.readDisclosureOpen();
              if(!lastDisclosureOpen || *lastDisclosureOpen!=value) {details->setOpen(value);lastDisclosureOpen=value;}
            } else if(lastDisclosureOpen) {details->setOpen(false);lastDisclosureOpen.reset();}
          }
          if (d.readRichText) widget->setRichText(d.readRichText());
          else if (d.readText) widget->setText(d.readText());
          if (toggle) {
            if (d.readChecked) {
              const auto value = d.readChecked();
              if (!lastChecked || value != *lastChecked) {
                toggle->setChecked(value);
                lastChecked = value;
              }
            } else if (lastChecked) {
              toggle->setChecked(false);
              lastChecked.reset();
            }
          }
          auto projectDefault=[&](auto* control) {
            if(!control)return;
            if(d.readDefaultChecked) {
              const auto value=d.readDefaultChecked();
              if(!lastDefaultChecked||*lastDefaultChecked!=value) {
                control->setDefaultChecked(value);lastDefaultChecked=value;
              }
            } else if(lastDefaultChecked) {control->setDefaultChecked(false);lastDefaultChecked.reset();}
          };
          projectDefault(dynamic_cast<ui::CheckBox*>(widget.get()));
          projectDefault(dynamic_cast<ui::RadioButton*>(widget.get()));
          auto projectIndeterminate=[&](auto* control) {
            if(!control)return;
            if(d.readIndeterminate) {
              const auto value=d.readIndeterminate();
              if(!lastIndeterminate||*lastIndeterminate!=value) {
                control->setIndeterminate(value);lastIndeterminate=value;
              }
            } else if(lastIndeterminate) {control->setIndeterminate(false);lastIndeterminate.reset();}
          };
          projectIndeterminate(dynamic_cast<ui::CheckBox*>(widget.get()));
          projectIndeterminate(dynamic_cast<ui::ProgressBar*>(widget.get()));
          if (choice) {
            if (d.readSelection) {
              const auto index = d.readSelection();
              if (!lastSelection || index != *lastSelection) {
                choice->setSelectedIndex(index);
                lastSelection = index;
              }
            } else if (lastSelection) {
              choice->setSelectedIndex(-1);
              lastSelection.reset();
            }
          }
          if(auto* canvas=dynamic_cast<ui::Canvas*>(widget.get())) {
            canvas->setPainter(d.canvasPaint); canvas->setMeasure(d.canvasMeasure);
          }
          if (auto* file=dynamic_cast<ui::FileInput*>(widget.get())) {
            file->setAccept(d.fileAccept); file->setMultiple(d.fileMultiple);
          }
          if (auto* picker = dynamic_cast<ui::ColorPicker*>(widget.get())) {
            if (d.readColor) {
              auto value = d.readColor();
              if (!lastColor || *lastColor != value) {
                picker->setValue(value);
                lastColor = value;
              }
            } else if (lastColor) { picker->setValue(ui::ColorPicker::defaultValue); lastColor.reset(); }
          }
          if (auto* picker = dynamic_cast<ui::DatePicker*>(widget.get())) {
            if (d.readDate) {
              auto value = d.readDate();
              if (!lastDate || *lastDate != value) {
                picker->setValue(value);
                lastDate = value;
              }
            } else if (lastDate) { picker->setValue(ui::DatePicker::defaultValue); lastDate.reset(); }
          }
          if (textControl && d.readStringValue) {
            auto value = d.readStringValue();
            if (!lastStringValue || value != *lastStringValue) {
              textControl->setValue(value);
              lastStringValue = std::move(value);
            }
          }
          if (rangeControl) {
            // Apply bounds before an explicit value, like the native builder.
            if (rangeControl->range() != d.bounds) rangeControl->setRange(d.bounds);
            if (d.readValue) {
              const auto value = d.readValue();
              if (!lastRangeValue || value != *lastRangeValue) {
                rangeControl->setValue(value);
                lastRangeValue = value;
              }
            } else if (lastRangeValue) {
              rangeControl->setValue(0);
              lastRangeValue.reset();
            }
          }
        }

        void configure(const Description* previous) {
          auto& d = spec;
          if (!previous || previous->scoped != d.scoped || previous->globals != d.globals) {
            apply(id, "boundary", {}, d.scoped.has_value());
            for (auto& uri : d.globals) {
              apply(id, "global", uri);
            }
            if (d.scoped && !d.scoped->empty()) {
              for (auto& uri : *d.scoped) {
                if (document::isInlineStyleSource(uri)) {
                  auto css = document::inlineStyleText(uri);
                  document::validateRuntimeStyle(css);
                  apply(id, "scopeInline", std::string(css));
                } else apply(id, "scope", uri);
              }
              apply(id, "finishScope");
            }
          }
          apply(id, "name", d.accessible);
          widget->setId(d.publicId);
          widget->setFormName(d.formNameValue);
          widget->setDataAttributes(d.dataAttributesValue);
          if (isTableCell(*d.kind) || isTableMetadata(*d.kind)) widget->setColumnSpan(d.columnSpanValue);
          if (*d.kind == Type::Th) widget->setHeaderScope(d.headerScopeValue);
          if (*d.kind == Type::Label) static_cast<ui::Label&>(*widget).setLabelFor(d.labelTarget);
          if (auto* button = dynamic_cast<ui::Button*>(widget.get())) button->setRole(d.buttonRole);
          std::vector<std::string> classes;
          constexpr std::string_view space = " \t\n\r\f";
          auto rest = std::string_view(d.classesValue);
          while (!rest.empty()) {
            auto start = rest.find_first_not_of(space);
            if (start == rest.npos) break;
            rest.remove_prefix(start);
            auto end = rest.find_first_of(space);
            classes.emplace_back(rest.substr(0, end));
            if (end == rest.npos) break;
            rest.remove_prefix(end);
          }
          widget->setClasses(std::move(classes));
          widget->setDirection(d.presentationDirection);
          widget->setLanguage(d.contentLanguage);
          if (!previous || previous->declarations != d.declarations || previous->layout != d.layout) {
            widget->setCss(d.declarations);
            widget->setBox(d.layout);
          }
          if (textControl) {
            textControl->setPlaceholder(d.placeholderText);
            textControl->setReadOnly(d.textReadOnly);
            if (textControl->inputKind() != d.textKind) {
              textControl->setPassword(false);
              textControl->setInputKind(d.textKind);
            }
            textControl->setPassword(d.textPassword);
            textControl->setRequired(d.textRequired);
            textControl->setMaxLength(d.textLimit);
            textControl->setValidator(d.textValidator);
            if (auto* area = dynamic_cast<ui::TextArea*>(textControl)) {
              area->setWrap(d.textWrap);
              area->setAcceptTab(d.textAcceptTab);
              area->setAcceptEnter(d.textAcceptEnter);
            }
            if (previous && previous->readStringValue && !d.readStringValue) {
              textControl->setValue({});
              lastStringValue.reset();
            }
          }
          if (previous && previous->referenceSlot && previous->referenceSlot!=d.referenceSlot && *previous->referenceSlot==widget.get()) *previous->referenceSlot=nullptr;
          if (d.referenceSlot) *d.referenceSlot=widget.get();
          if (auto* portal = dynamic_cast<ui::Portal*>(widget.get())) {
            portal->setPlacement(d.overlayPlacement); portal->setAlignment(d.overlayAlignment);
            portal->setOffset(d.overlayOffset); portal->setViewportPadding(d.overlayPadding);
            portal->setAnchorRect(d.overlayRect); portal->setFallbacks(d.overlayFallbacks);
            portal->setFlip(d.overlayFlip); portal->setShift(d.overlayShift);
            portal->setMatchWidth(d.overlayMatchWidth); portal->setMatchHeight(d.overlayMatchHeight);
            portal->setFitAvailable(d.overlayFit); portal->setDestination(d.overlayDestination);
            portal->setPriority(d.overlayPriority); portal->setInteractive(d.overlayInteractive);
            portal->setPassThrough(d.overlayPassThrough); portal->setRestoreFocus(d.overlayRestore);
            portal->setPresentation(d.overlayPresentation); portal->setAnchor(d.overlayAnchor);
            if(auto* popup=dynamic_cast<ui::Popup*>(portal)) {
              popup->setDismissOnEscape(d.overlayEscape);
              popup->setDismissOnOutsideClick(d.overlayOutside); popup->setForwardOutsidePress(d.overlayForward);
              popup->setFocusOnOpen(d.overlayFocus); popup->setDeferExit(d.overlayDefer);
            }
            if(auto* dialog=dynamic_cast<ui::Dialog*>(portal)) dialog->setModal(d.overlayModal);
          }
          if (auto* panel = dynamic_cast<ui::Panel*>(widget.get())) {
            panel->setOrientation(d.panelAxis);
          }
          if (auto* separator = dynamic_cast<ui::Separator*>(widget.get())) {
            separator->setOrientation(d.separatorAxis);
          }
          if (auto* image = dynamic_cast<ui::Image*>(widget.get())) {
            image->setAlt(d.alternative);
            image->setFit(d.imageFit);
            if(d.kind==Type::Picture && (!previous || previous->pictureSources!=d.pictureSources))image->setSources(d.pictureSources);
            if (!previous || previous->uri != d.uri) image->setSourceUri(d.uri);
          }
        }

        void refresh(bool changed = false, const Description* previous = nullptr) {
          if (!changed && !branch.dirty) {
            return;
          }
          branch.dirty = false;
          bool evaluate = changed || (token && token->dirty);
          if (render && evaluate) {
            detail::Evaluation tracking(token, branch);
            auto child = render();
            child.globals.insert(child.globals.begin(), spec.globals.begin(), spec.globals.end());
            child.styles({}, spec.scoped.value_or(Description::Sheets{}));
            reconcile(Fragment(std::move(child)));
          } else {
            // Match native configureFirst: group membership is selected before
            // evaluating checked bindings, even on a retained radio.
            if (id && changed) {
              if (choice && choice->options() != spec.choices) choice->setOptions(spec.choices);
              if (textControl && textControl->suggestions() != spec.suggestionList) textControl->setSuggestions(spec.suggestionList);
              if (auto* radio = dynamic_cast<ui::RadioButton*>(widget.get())) {
                if (!previous || previous->radioGroup != spec.radioGroup)
                  radio->setGroup(spec.radioGroup);
              }
            }
            if (id && evaluate) {
              detail::Evaluation tracking(token, branch);
              properties();
            }
            if (id && changed) {
              configure(previous);
              reconcile(std::move(spec.children));
            } else {
              for (auto& child : children) {
                child->refresh();
              }
            }
          }
          if (id && !children.empty()) {
            auto* panel = dynamic_cast<ui::Panel*>(widget.get());
            if (!panel) throw std::logic_error("Only panels can contain child widgets");
            if (panel->widgetType()==Type::Table) {
              std::vector<Type> sequence;
              for (auto& child:children) sequence.push_back(child->element().widgetType());
              if(!ui::detail::validTableChildren(sequence)) throw std::invalid_argument("Invalid table child order");
            }
            for (size_t i = 0; i < children.size(); ++i) {
              portable_detail::placeDeclarativeWidget(children[i]->element(), panel, i);
            }
          }
          if (auto* popup=dynamic_cast<ui::Popup*>(widget.get()); popup && pendingOpen) {
            const bool value=*pendingOpen; pendingOpen.reset();
            if (!lastOpen || *lastOpen!=value) { lastOpen=value; popup->setOpen(value); }
            if (!spec.readOpen) lastOpen.reset();
          }
        }
    };

    std::unique_ptr<Node> root;
    ui::Context* owner{};

    void flush() {
      if (root) {
        root->refresh();
        portable_detail::placeDeclarativeWidget(root->element(), nullptr, 0);
        portable_detail::refreshOverlayAnchors();
      }
    }

    void guarded(auto fn) {
      if (busy) {
        throw std::logic_error("Reentrant UI operation");
      }
      busy = true;
      try {
        fn();
      } catch (const std::exception& e) {
        root.reset();
        owner = nullptr;
        try { portable_detail::clearImperativeRoot(); apply(0, "error", e.what()); } catch (...) {}
      } catch (...) {
        root.reset();
        owner = nullptr;
        try { portable_detail::clearImperativeRoot(); apply(0, "error", "Unknown C++ failure"); } catch (...) {}
      }
      busy = false;
    }
  }  // namespace

  static bool hasRoot() { return bool(root); }


  static void mountRoot(ui::Context* context, Description value, const Theme* theme) {
    if (portable_detail::hasImperativeRoot()) throw std::logic_error("The portable backend already has an imperative root");
    if (root && owner != context) throw std::logic_error("A different Context owns the UI root");
    guarded([&] {
      root.reset();
      owner = context;
      apply(0, "reset");
      apply(0, "start");
      portable_detail::applyDocumentHead(context);
      apply(0, "direction", context && context->direction() == Direction::RightToLeft ? "rtl" : "ltr");
      apply(0, "language", context ? context->language() : std::string{}, 1);
      portable_detail::projectTheme(theme);
      root = std::make_unique<Node>(std::move(value), nullptr);
      root->refresh(true);
      flush();
    });
  }

  void setContent(Description value) { mountRoot(nullptr, std::move(value), {}); }
  void setContent(Description value, std::shared_ptr<const Theme> theme) {
    mountRoot(nullptr, std::move(value), theme.get());
  }
  void setContent(ui::Context& context, Description value) {
    mountRoot(&context, std::move(value), context.activeTheme().get());
  }

  void unmount() {
    if (portable_detail::hasImperativeRoot()) throw std::logic_error("The portable backend has an imperative root");
    guarded([] {
      root.reset();
      owner = nullptr;
      apply(0, "reset");
    });
  }

  void unmount(ui::Context& context) {
    if (owner == &context) unmount();
  }

  void update() {
    guarded(flush);
  }

  // Context lifetime and platform events are shared. Web retains the existing
  // C exports; UIKit sends the same event through its native callback.
  static void clearContext(ui::Context* context) noexcept {
    if (owner != context) return;
    root.reset();
    owner = nullptr;
    try { apply(0, "reset"); } catch (...) {}
  }

  static bool ownsRoot(ui::Context* context) { return root && owner == context; }

  static void updateOwner(ui::Context* context) {
    if (owner == context) update();
  }

  static void clearRoot() {
    if (portable_detail::hasImperativeRoot()) guarded(portable_detail::clearImperativeRoot);
    else unmount();
  }

  static void dispatch(int id, int event, double value) {
    if (busy || !portable_detail::interactive(id)) return;
    guarded([&] { portable_detail::dispatchWidgetEvent(id, event, value); });
  }
}  // namespace ladybyte::ui::declarative

namespace ladybyte::ui::portable_detail {
  bool hasDeclarativeRoot() { return declarative::hasRoot(); }
  bool ownsDeclarativeRoot(Context* context) { return declarative::ownsRoot(context); }
  void clearDeclarativeContext(Context* context) noexcept { declarative::clearContext(context); }
  void updateContext(Context* context) { declarative::updateOwner(context); }
  void clear() { declarative::clearRoot(); }
  void handleEvent(int id, int event, double value) { declarative::dispatch(id, event, value); }
}
