#include <ladybyte/ui/declarative.h>
#include "bridge.h"

#include <emscripten.h>
#include <unordered_map>
#include <unordered_set>

namespace ladybyte::ui::web_detail {
  namespace {
    // Bridge v1. Strings are borrowed for one synchronous call.
    // clang-format off
    EM_JS_DEPS(ladybyte_dom, "$UTF8ToString");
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
}

namespace ladybyte::ui::declarative {
  namespace {
    using web_detail::apply;
    struct Node;
    std::unordered_map<int, Node*> live;
    bool busy = false;

    struct Node {
        detail::Branch branch;
        std::shared_ptr<detail::Dependency> token;
        Description::Render render;
        Description spec;
        int id{};
        std::vector<std::unique_ptr<Node>> children;

        Node(Description value, detail::Branch* parent)
          : branch{parent},
            spec(std::move(value)) {
          if (spec.instantiate) {
            render = spec.instantiate();
            spec.instantiate = {};
          } else {
            if (!spec.kind) throw std::invalid_argument("Missing widget type");
            id = web_detail::createWidget(*spec.kind);
            try {
              live.emplace(id, this);
            } catch (...) {
              web_detail::removeWidget(id);
              throw;
            }
          }
        }

        ~Node() {
          if (id) {
            web_detail::removeWidget(id);
            live.erase(id);
          }
        }

        int element() const {
          return id ? id : children.at(0)->element();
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
          apply(id, "visible", {}, !d.readVisible || d.readVisible());
          apply(id, "enabled", {}, !d.readEnabled || d.readEnabled());
          if (d.readText) {
            apply(id, "text", d.readText());
          }
          if (d.kind == Type::Slider || d.kind == Type::ProgressBar) {
            auto [min, max, step] = d.bounds;
            double value = d.readValue ? d.readValue() : 0;
            if (!(min < max && step > 0 && std::isfinite(max - min) && std::isfinite(step)
                  && std::isfinite(value))) {
              throw std::invalid_argument("Invalid range or value");
            }
            value = std::clamp(value, min, max);
            if (d.kind == Type::Slider) {
              apply(id, "min", {}, min);
              apply(id, "step", {}, step);
              apply(id, "max", {}, max);
              if (d.readValue) {
                apply(id, "value", {}, value);
              }
            } else {
              apply(id, "max", {}, max - min);
              apply(id, "value", {}, value - min);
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
          apply(id, "id", d.publicId);
          apply(id, "name", d.accessible);
          apply(id, "classes", d.classesValue);
          if (!previous || previous->declarations != d.declarations
            || previous->layout != d.layout) {
            apply(id, "css", d.declarations);
            auto& box = d.layout;
            apply(id, "expand", {}, box.expand);
            apply(id, "align", {}, int(box.align));
            apply(id, "minWidth", {}, box.limits.min.width);
            apply(id, "minHeight", {}, box.limits.min.height);
            apply(id, "maxWidth", {}, box.limits.max.width);
            apply(id, "maxHeight", {}, box.limits.max.height);
            apply(id, "marginTop", {}, box.margin.top);
            apply(id, "marginRight", {}, box.margin.right);
            apply(id, "marginBottom", {}, box.margin.bottom);
            apply(id, "marginLeft", {}, box.margin.left);
          }
          if (d.kind == Type::Image) {
            apply(id, "alt", d.alternative);
            if (!previous || previous->uri != d.uri) {
              apply(id, "source", d.uri);
            }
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
          if (id) {
            for (size_t i = 0; i < children.size(); ++i) {
              apply(children[i]->element(), "place", std::to_string(id), i);
            }
          }
        }
    };

    std::unique_ptr<Node> root;

    void flush() {
      if (root) {
        root->refresh();
        apply(root->element(), "place", "0");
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
        if (web_detail::dispatchImperative(id, event) || !live.contains(id)) return;
        auto& d = live.at(id)->spec;
        if (event == 0 && d.click) {
          d.click();
        }
        if ((event >= 1 && event <= 3) && d.kind == Type::Slider && std::isfinite(value)
          && value >= d.bounds.minimum && value <= d.bounds.maximum) {
          const auto steps = (value - d.bounds.minimum) / d.bounds.step;
          if (!std::isfinite(steps) || std::abs(steps - std::round(steps)) > 1e-7) {
            return;
          }
          auto& fn = event == 1 && d.input ? d.input : d.change;
          if (fn && (event != 3 || d.input)) {
            fn(ValueChanged{value});
          }
        }
      });
    }
  }
}  // namespace ladybyte::ui::declarative

namespace ladybyte::ui::web_detail {
  bool hasDeclarativeRoot() { return declarative::hasRoot(); }
}
