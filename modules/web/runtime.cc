#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui.h>
#include "bridge.h"

#include <emscripten.h>
#include <unordered_map>
#include <unordered_set>

namespace ladybyte::ui::web_detail {
  namespace {
    // Bridge v1. Strings are borrowed for one synchronous call.
    // clang-format off
    EM_JS_DEPS(ladybyte_dom, "$UTF8ToString,$lengthBytesUTF8,$stringToUTF8");
    EM_JS(int, lb_dom_send, (int id, const char* name, const char* data, double number), {
      try {
        Module.dom.apply(id, UTF8ToString(name), UTF8ToString(data), number);
        return 1;
      } catch (e) {
        Module.dom.error(e);
        return 0;
      }
    });

    // clang-format on

  }

  void apply(int id, const char* name, const std::string& data, double number) {
    if (data.contains('\0') || !lb_dom_send(id, name, data.c_str(), number)) {
      throw std::runtime_error(std::string("DOM operation failed: ") + name);
    }
  }

  namespace {
    // clang-format off
    EM_JS(int, lb_interactive, (int id), {
      return Module.dom.interactive(id) ? 1 : 0;
    });

    EM_JS(int, lb_select_open, (int id), {
      return Module.dom.selectOpen(id) ? 1 : 0;
    });

    EM_JS(int, lb_has_image, (const char* uri), {
      return Module.dom.hasImage(UTF8ToString(uri)) ? 1 : 0;
    });

    EM_JS(int, lb_text_length, (int id), {
      const value = Module.dom.textValue(id);
      const n = lengthBytesUTF8(value);
      return n <= 16777216 ? n : -1;
    });
    EM_JS(int, lb_text_copy, (int id, char* output, int capacity), {
      const value = Module.dom.textValue(id);
      if (lengthBytesUTF8(value) !== capacity - 1) return 0;
      stringToUTF8(value, output, capacity);
      return 1;
    });
    EM_JS(int, lb_graphemes, (const char* data, int length), {
      try {
        const decoder = new TextDecoder("utf-8", {fatal:true,ignoreBOM:true});
        const text = decoder.decode(HEAPU8.subarray(data, data + length));
        let count = 0;
        for (const item of new Intl.Segmenter(undefined, {granularity:"grapheme"}).segment(text)) ++count;
        return count;
      } catch (_) { return -1; }
    });

    // clang-format on
    int domKind(Type type) {
      switch (type) {
        case Type::Panel: return 0;
        case Type::Toolbar: return 1;
        case Type::Label: return 2;
        case Type::Button: return 3;
        case Type::Image: return 4;
        case Type::Slider: return 5;
        case Type::ProgressBar: return 6;
        case Type::Element: return 7;
        case Type::TextInput: return 8;
        case Type::TextArea: return 9;
        case Type::CheckBox: return 10;
        case Type::RadioButton: return 11;
        case Type::Switch: return 12;
        case Type::ComboBox: return 13;
        case Type::Select: return 14;
        case Type::SpinBox: return 15;
        case Type::Separator: return 16;
        default: throw std::invalid_argument("Widget is not implemented by Web");
      }
    }

    int serial = 0;
  }
  int createWidget(Type type) {
    if (serial == INT_MAX) throw std::overflow_error("DOM handles exhausted");
    const int id = ++serial;
    apply(id, "create", {}, domKind(type));
    return id;
  }
  void removeWidget(int id) noexcept {
    lb_dom_send(id, "remove", "", 0);
  }
  bool interactive(int id) { return lb_interactive(id); }
  bool selectOpen(int id) { return lb_select_open(id); }
  bool hasImage(const std::string& uri) { return lb_has_image(uri.c_str()); }
  std::string readDomText(int id) {
    const int size = lb_text_length(id);
    if (size < 0) throw std::invalid_argument("Web text exceeds 16 MiB");
    std::string value(size + 1, '\0');
    if (!lb_text_copy(id, value.data(), size + 1)) throw std::invalid_argument("Invalid DOM text");
    value.resize(size);
    return value;
  }
  std::size_t countGraphemes(std::string_view value) {
    if (value.size() > 16777216 || value.contains('\0')) throw std::invalid_argument("Invalid Web editor UTF-8");
    const int count = lb_graphemes(value.data(), value.size());
    if (count < 0) throw std::invalid_argument("Invalid Web editor UTF-8 or unavailable grapheme segmentation");
    return static_cast<std::size_t>(count);
  }
}

namespace ladybyte::ui::declarative {
  namespace {
    using web_detail::apply;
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
        core::EventConnection clicked, textChanged, submitted, checkedChanged, selectionChanged, spinChanged;
        std::optional<std::string> lastStringValue;
        std::optional<double> lastRangeValue;
        std::optional<bool> lastChecked;
        std::optional<int> lastSelection;

        Node(Description value, detail::Branch* parent)
          : branch{parent},
            spec(std::move(value)) {
          if (spec.instantiate) {
            render = spec.instantiate();
            spec.instantiate = {};
          } else {
            if (!spec.kind) throw std::invalid_argument("Missing widget type");
            switch (*spec.kind) {
              case Type::Panel: widget = std::make_unique<ui::Panel>(); break;
              case Type::Label: widget = std::make_unique<ui::Label>(); break;
              case Type::Button: widget = std::make_unique<ui::Button>(""); break;
              case Type::CheckBox: widget = std::make_unique<ui::CheckBox>(); break;
              case Type::RadioButton: widget = std::make_unique<ui::RadioButton>(); break;
              case Type::ComboBox: widget = std::make_unique<ui::ComboBox>(); break;
              case Type::Select: widget = std::make_unique<ui::Select>(); break;
              case Type::Switch: widget = std::make_unique<ui::Switch>(); break;
              case Type::Image: widget = std::make_unique<ui::Image>(); break;
              case Type::TextArea: widget = std::make_unique<ui::TextArea>(); break;
              case Type::TextInput: widget = std::make_unique<ui::TextInput>(); break;
              case Type::Toolbar: widget = std::make_unique<ui::Toolbar>(); break;
              case Type::Slider: widget = std::make_unique<ui::Slider>(); break;
              case Type::SpinBox: widget = std::make_unique<ui::SpinBox>(); break;
              case Type::Separator: widget = std::make_unique<ui::Separator>(); break;
              case Type::ProgressBar: widget = std::make_unique<ui::ProgressBar>(); break;
              default: throw std::invalid_argument("Widget is not implemented by Web");
            }
            // All supported descriptions own actual retained widgets in
            // the common element/event registry.
            id = web_detail::mountDeclarativeWidget(*widget);
            textControl = dynamic_cast<ui::TextInput*>(widget.get());
            rangeControl = dynamic_cast<ui::RangeControl*>(widget.get());
            toggle = dynamic_cast<ui::Toggle*>(widget.get());
            choice = dynamic_cast<ui::ComboBox*>(widget.get());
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
            if (auto* spin = dynamic_cast<ui::SpinBox*>(widget.get())) {
              spinChanged = spin->events.subscribe<ValueChanged>([this](const ValueChanged& e) {
                for (auto& callback : spec.spinChanges) callback(e);
              });
            }
            if (auto* slider = dynamic_cast<ui::Slider*>(widget.get())) {
              web_detail::observeSlider(*slider, [this](int event, const ValueChanged& value) {
                auto& fn = event == 1 && spec.input ? spec.input : spec.change;
                if (fn && (event != 3 || spec.input)) fn(value);
              });
            }
          }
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
          const bool visible = !d.readVisible || d.readVisible();
          const bool enabled = !d.readEnabled || d.readEnabled();
          widget->setVisible(visible);
          widget->setEnabled(enabled);
          if (d.readText) widget->setText(d.readText());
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
                apply(id, "scope", uri);
              }
              apply(id, "finishScope");
            }
          }
          apply(id, "name", d.accessible);
          widget->setId(d.publicId);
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
          if (!previous || previous->declarations != d.declarations || previous->layout != d.layout) {
            widget->setCss(d.declarations);
            widget->setBox(d.layout);
          }
          if (textControl) {
            textControl->setPlaceholder(d.placeholderText);
            textControl->setReadOnly(d.textReadOnly);
            textControl->setPassword(d.textPassword);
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
          if (auto* separator = dynamic_cast<ui::Separator*>(widget.get())) {
            separator->setOrientation(d.separatorAxis);
          }
          if (auto* image = dynamic_cast<ui::Image*>(widget.get())) {
            image->setAlt(d.alternative);
            image->setFit(d.imageFit);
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
              if (choice && choice->items() != spec.choices) choice->setItems(spec.choices);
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
            for (size_t i = 0; i < children.size(); ++i) {
              web_detail::placeDeclarativeWidget(children[i]->element(), panel, i);
            }
          }
        }
    };

    std::unique_ptr<Node> root;

    void flush() {
      if (root) {
        root->refresh();
        web_detail::placeDeclarativeWidget(root->element(), nullptr, 0);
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
        try { web_detail::clearImperativeRoot(); apply(0, "error", e.what()); } catch (...) {}
      } catch (...) {
        root.reset();
        try { web_detail::clearImperativeRoot(); apply(0, "error", "Unknown C++ failure"); } catch (...) {}
      }
      busy = false;
    }
  }  // namespace

  static bool hasRoot() { return bool(root); }

  void setContent(Description value) {
    if (web_detail::hasImperativeRoot()) throw std::logic_error("The Web module already has an imperative root");
    guarded([&] {
      root.reset();
      apply(0, "reset");
      apply(0, "start");
      root = std::make_unique<Node>(std::move(value), nullptr);
      root->refresh(true);
      flush();
    });
  }

  void unmount() {
    if (web_detail::hasImperativeRoot()) throw std::logic_error("The Web module has an imperative root");
    guarded([] {
      root.reset();
      apply(0, "reset");
    });
  }

  void update() {
    guarded(flush);
  }

  extern "C" {
    EMSCRIPTEN_KEEPALIVE void lb_flush() {
      update();
    }

    EMSCRIPTEN_KEEPALIVE void lb_clear() {
      if (web_detail::hasImperativeRoot()) {
        guarded(web_detail::clearImperativeRoot);
        return;
      }
      unmount();
    }

    EMSCRIPTEN_KEEPALIVE void lb_event(int id, int event, double value) {
      if (busy || !web_detail::interactive(id)) {
        return;
      }
      guarded([&] {
        web_detail::dispatchWidgetEvent(id, event, value);
      });
    }
  }
}  // namespace ladybyte::ui::declarative

namespace ladybyte::ui::web_detail {
  bool hasDeclarativeRoot() { return declarative::hasRoot(); }
}
