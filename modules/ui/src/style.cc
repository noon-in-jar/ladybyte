#include <ladybyte/css.h>
#include <ladybyte/css/detail/number.h>
#include <ladybyte/ui/context.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <ranges>
#include <sstream>

namespace ladybyte::ui {
  namespace {

    animation::Seconds timeValue(std::string_view value, bool duration) {
      auto tokens = css::lex(value);
      if (tokens && tokens->size() == 2 && tokens->front().kind == css::TokenKind::Dimension
        && value.ends_with("s")) {
        bool ms = value.ends_with("ms");
        value.remove_suffix(ms ? 2 : 1);
        if (value.starts_with('+')) {
          value.remove_prefix(1);
        }
        double n{};
        auto end = value.data() + value.size();
        auto [p, ec] = std::from_chars(value.data(), end, n);
        if (ec == std::errc{} && p == end && std::isfinite(n) && (!duration || n >= 0)) {
          return animation::Seconds(ms ? n / 1000 : n);
        }
      }
      throw std::invalid_argument(
        duration ? "Expected nonnegative duration in s or ms" : "Expected delay in s or ms");
    }

    void applyDeclarations(detail::CssStyle& style,
      const css::Node& rule,
      const Context::ImageLookup& images = {}) {
      for (const auto& declaration : rule.children) {
        if (declaration.kind != css::NodeKind::Declaration || declaration.important) {
          throw std::invalid_argument("Expected simple CSS declarations without priority");
        }
        const auto& key = declaration.name;
        const auto& value = declaration.value;
        if (key == "transition-property") {
          constexpr std::string_view properties[] = {"all",
            "none",
            "color",
            "background",
            "background-color",
            "placeholder-color",
            "border-color",
            "border-width",
            "border-radius",
            "width",
            "height",
            "gap",
            "padding",
            "margin",
            "font-size",
            "font-weight",
            "font-style",
            "font-family",
            "overflow",
            "background-image"};
          if (!std::ranges::contains(properties, value)) {
            throw std::invalid_argument("Unknown transition property");
          }
          style.property = value == "background" ? "background-color" : value;
        } else if (key == "transition-duration") {
          style.duration = timeValue(value, true);
        } else if (key == "transition-delay") {
          style.delay = timeValue(value, false);
        } else if (key == "transition-timing-function") {
          auto curve = css::parseTimingFunction(declaration);
          if (!curve) {
            throw std::invalid_argument(curve.error().message);
          }
          style.timing = *curve;
        } else if (key == "background-image" && images) {
          style.backgroundImage = images(value);
        } else if (detail::applyBasicDeclaration(style, declaration)) {
          // Shared value subset.
        } else if (key == "overflow" || key == "overflow-x" || key == "overflow-y") {
          if (value != "scroll" && value != "auto" && value != "hidden")
            throw std::invalid_argument("Expected overflow: auto, scroll or hidden");
          const bool enabled = value != "hidden";
          if (key != "overflow-y") style.scrollX = enabled;
          if (key != "overflow-x") style.scrollY = enabled;
        } else if (key == "scrollbar-width") {
          if (value == "auto") style.scrollbarWidth = ScrollbarWidth::Auto;
          else if (value == "thin") style.scrollbarWidth = ScrollbarWidth::Thin;
          else if (value == "none") style.scrollbarWidth = ScrollbarWidth::None;
          else throw std::invalid_argument("Expected scrollbar-width: auto, thin or none");
        } else if (key == "scrollbar-size") {
          if (value == "auto") style.scrollbarSize = 0.f;
          else {
            auto pixels = std::string_view(value);
            float size{};
            if (!pixels.ends_with("px"))
              throw std::invalid_argument("Expected scrollbar-size: auto or positive px");
            pixels.remove_suffix(2);
            if (!css::detail::number(pixels, size) || !(size > 0) || !std::isfinite(size))
              throw std::invalid_argument("Expected scrollbar-size: auto or positive px");
            style.scrollbarSize = size;
          }
        } else {
          throw std::invalid_argument("Unsupported CSS declaration: " + key + ": " + value);
        }
      }
    }
  }  // namespace

  void detail::CssStyle::apply(Style& s) const {
    if (property) {
      s.transition.property = *property;
    }
    if (duration) {
      s.transition.duration = *duration;
    }
    if (delay) {
      s.transition.delay = *delay;
    }
    if (timing) {
      s.transition.timing = *timing;
    }
    if (placeholder) {
      s.placeholder = *placeholder;
    }
    if (foreground) {
      s.foreground = *foreground;
    }
    if (background) {
      s.background = *background;
    }
    mergeFrame(s.frame, frame);
    if (gap) {
      s.gap = *gap;
    }
    if (padding) {
      s.padding = *padding;
    }
    if (family) {
      s.font.family = *family;
    }
    if (backgroundImage) {
      s.backgroundImage = backgroundImage;
    }
    if (fontSize) {
      s.font.size = *fontSize;
    }
    if (bold) {
      s.font.bold = *bold;
    }
    if (italic) {
      s.font.italic = *italic;
    }
    if (scrollX || scrollY) {
      // Resolve both axes before updating the legacy aggregate boolean, so a
      // higher-specificity longhand never enables the other axis by accident.
      const bool x = scrollX.value_or(s.scrollX.value_or(s.scrollable));
      const bool y = scrollY.value_or(s.scrollY.value_or(s.scrollable));
      s.scrollX = x;
      s.scrollY = y;
      s.scrollable = x || y;
    }
    if (scrollbarWidth) s.scrollbarWidth = *scrollbarWidth;
    if (scrollbarSize) s.scrollbarSize = *scrollbarSize;
    if (width) {
      s.width = *width;
    }
    if (height) {
      s.height = *height;
    }
    if (margin) {
      s.margin = *margin;
    }
  }

  void Element::setCss(std::string_view declarations) {
    setCssFrom(declarations, {});
  }

  void Element::setCssFrom(std::string_view declarations, std::string baseUri) {
    if (type_ == Type::MenuBar) {
      throw std::invalid_argument("MenuBar does not accept CSS");
    }
    auto parsed = css::parse("*{" + std::string(declarations) + "}");
    if (!parsed) {
      throw std::invalid_argument(parsed.error().message);
    }
    if (parsed->rules.size() != 1) {
      throw std::invalid_argument("Expected inline declarations");
    }
    detail::CssStyle next;
    auto& rule = parsed->rules.front();
    decltype(variables_) vars;
    decltype(inlineImage_) image;
    std::erase_if(rule.children, [&](auto& d) {
      if (d.kind != css::NodeKind::Declaration || d.important) {
        return false;
      }
      if (d.name.starts_with("--")) {
        vars[d.name] = d.value;
      } else if (d.name == "background-image") {
        if (!d.value.starts_with("var(")) {
          auto url = css::parseUrl(d, d.value);
          if (!url) {
            throw std::invalid_argument(url.error().message);
          }
          if (!url->contains("://") && !baseUri.contains("://")) {
            throw std::invalid_argument("Relative background-image requires a base URI");
          }
        }
        image = std::make_shared<css::Node>(d);
        image->sourceUri = baseUri;
      } else {
        return false;
      }
      return true;
    });
    applyDeclarations(next, rule);
    variables_ = std::move(vars);
    inlineImage_ = std::move(image);
    css_ = next;
    invalidateLayout();
  }

  void Context::setStyleSheet(std::string_view source) {
    setStyleSheetFrom(source, {});
  }

  void Context::setStyleSheetFrom(std::string_view source, std::string baseUri) {
    auto parsed = css::parse(source);
    if (!parsed) {
      throw std::invalid_argument(parsed.error().message);
    }
    for (auto& rule : parsed->rules) {
      for (auto& d : rule.children) {
        if (d.name != "background-image") {
          continue;
        }
        if (!images_) {
          throw std::invalid_argument("Bind a resource loader for background-image");
        }
        d.sourceUri = baseUri;
        if (!d.value.starts_with("var(")) {
          auto url = css::parseUrl(d, d.value);
          if (!url) {
            throw std::invalid_argument(url.error().message);
          }
          if (!url->contains("://") && !baseUri.contains("://")) {
            throw std::invalid_argument("Relative background-image requires a base URI");
          }
        }
      }
    }
    applyStyleSheet(*parsed, {});
  }

  struct detail::Sheet {
      struct Rule : CssSelector {
          CssStyle style;
          std::map<std::string, std::string> variables;
          std::optional<css::Node> image;
      };

      Context::StyleSource source;
      std::vector<Rule> rules;

      explicit Sheet(Context::StyleSource input, const Context::ImageLookup& images = {})
        : source(std::move(input)) {
        if (!source.sheet) {
          throw std::invalid_argument("Missing stylesheet");
        }

        for (auto& node : source.sheet->rules) {
          if (node.kind != css::NodeKind::StyleRule) {
            throw std::invalid_argument("Expected CSS style rule");
          }
          Rule rule;
          static_cast<CssSelector&>(rule) = parseSelector(node.name);
          css::Node plain{};
          for (auto& d : node.children) {
            if (!d.important && d.kind == css::NodeKind::Declaration && d.name.starts_with("--")) {
              rule.variables[d.name] = d.value;
            } else if (!d.important && d.name == "background-image" && !images
              && d.kind == css::NodeKind::Declaration) {
              rule.image = d;
            } else {
              plain.children.push_back(d);
            }
          }
          applyDeclarations(rule.style, plain, images);
          rules.push_back(std::move(rule));
        }
      }
  };

  void Context::applyStyleSheet(const css::Stylesheet& sheet, const ImageLookup& images) {
    local_ = std::make_shared<detail::Sheet>(StyleSource{std::make_shared<css::Stylesheet>(sheet)},
      images);
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHead(document::Head head) {
    checkMutation();
    if (root_ || driver_) throw std::logic_error("Set document Head before mounting UI");
    decltype(documentStyles_) next;
    for (const auto& source : head.styles()) {
      if (source.linked) {
        next.push_back(acquire(identity_ ? identity_(source.value) : source.value));
      } else {
        auto parsed = css::parse(source.value);
        if (!parsed) throw std::invalid_argument(parsed.error().message);
        next.push_back(std::make_shared<detail::Sheet>(StyleSource{
          std::make_shared<css::Stylesheet>(std::move(*parsed))}));
      }
    }
    if (onDocumentTitle) onDocumentTitle(head.title());
    head_ = std::move(head);
    documentStyles_ = std::move(next);
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setStyleLoader(StyleLoader loader, ImageResolver images, StyleIdentity identity) {
    identity_ = std::move(identity);
    ++revision_;
    images_ = std::move(images);
    loader_ = std::move(loader);
  }

  std::shared_ptr<detail::Sheet> Context::acquire(const std::string& uri) {
    if (!loader_) {
      throw std::logic_error("Install a stylesheet loader before attaching " + uri);
    }
    auto& weak = sheets_[uri];
    if (auto existing = weak.lock()) {
      return existing;
    }
    auto sheet = std::make_shared<detail::Sheet>(loader_(uri));
    weak = sheet;
    return sheet;
  }

  void Context::replaceStyleSheets(std::vector<std::string> uris) {
    decltype(attached_) next;
    std::vector<std::string> unique;
    for (auto& uri : uris) {
      if (identity_) {
        uri = identity_(uri);
      }
      if (std::ranges::contains(unique, uri)) {
        continue;
      }
      unique.push_back(uri);
      next.push_back(acquire(uri));
    }
    attached_ = std::move(next);
    globals_ = std::move(unique);
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::attachStyleSheet(std::string uri) {
    if (identity_) {
      uri = identity_(uri);
    }
    if (std::ranges::contains(globals_, uri)) {
      return;
    }
    attached_.push_back(acquire(uri));
    globals_.push_back(std::move(uri));
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::detachStyleSheet(const std::string& uri) {
    auto next = globals_;
    std::erase(next, identity_ ? identity_(uri) : uri);
    replaceStyleSheets(std::move(next));
  }

  void Context::reloadStyleSheets() {
    std::vector<std::pair<std::shared_ptr<detail::Sheet>, detail::Sheet>> updates;
    for (auto& [uri, weak] : sheets_) {
      if (auto live = weak.lock()) {
        auto next = loader_(uri);
        if (next.sheet != live->source.sheet) {
          updates.emplace_back(live, std::move(next));
        } else {
          live->source.font = std::move(next.font);
        }
      }
    }
    ++revision_;
    for (auto& [live, next] : updates) {
      *live = std::move(next);
    }
    layoutDirty_ = paintDirty_ = true;
  }

  void Element::setStyleScope(std::vector<std::string> uris) {
    decltype(scoped_) next;
    if (context_) {
      for (auto& uri : uris) {
        if (document::isInlineStyleSource(uri)) {
          const auto css = document::inlineStyleText(uri);
          document::validateRuntimeStyle(css);
          auto parsed = css::parse(css);
          if (!parsed) throw std::invalid_argument(parsed.error().message);
          next.push_back(std::make_shared<detail::Sheet>(Context::StyleSource{
            std::make_shared<css::Stylesheet>(std::move(*parsed))}));
          continue;
        }
        if (context_->identity_) {
          uri = context_->identity_(uri);
        }
        next.push_back(context_->acquire(uri));
      }
    }
    scope_ = std::move(uris);
    scoped_ = std::move(next);
    invalidateLayout();
  }

  void Element::clearStyleScope() {
    scope_.reset();
    scoped_.clear();
    invalidateLayout();
  }

  void Context::cascade(const Element& target, Style& style) const {
    if (target.type_ == Type::MenuBar) {
      return;
    }
    using Sheet = detail::Sheet;

    std::vector<const Element*> ancestors;
    for (auto e = &target; e; e = e->parent_) {
      ancestors.push_back(e);
    }
    const Element* scope = nullptr;
    std::map<std::string, std::string> vars;
    const css::Node* image = nullptr;

    std::vector<const Sheet::Rule*> matches;
    auto inherit = [&](const detail::CssStyle& s) {
      if (s.foreground) {
        style.foreground = *s.foreground;
      }
      if (s.family) {
        style.font.family = *s.family;
      }
      if (s.fontSize) {
        style.font.size = *s.fontSize;
      }
      if (s.bold) {
        style.font.bold = *s.bold;
      }
      if (s.italic) {
        style.font.italic = *s.italic;
      }
    };
    for (auto e : ancestors | std::views::reverse) {
      if (e->scope_) {
        scope = e;
      }
      matches.clear();
      auto state = e->state();
      auto collect = [&](const auto& sheet) {
        for (auto& rule : sheet->rules) {
          if (!rule.matches(e->type_, e->id_, e->classes_, e == root_.get(), state)) continue;
          matches.push_back(&rule);
        }
      };
      if (local_) {
        collect(local_);
      }
      for (auto& sheet : attached_) {
        collect(sheet);
      }
      for (auto& sheet : documentStyles_) collect(sheet);
      if (scope) {
        for (auto& sheet : scope->scoped_) {
          collect(sheet);
        }
      }
      std::ranges::stable_sort(matches, {}, [](auto m) {
        return m->rank;
      });
      for (auto rule : matches) {
        for (auto& [name, value] : rule->variables) {
          vars[name] = value;
        }
        if (e == &target) {
          rule->style.apply(style);
          if (rule->image) {
            image = &*rule->image;
          }
        } else {
          // Only explicitly specified text properties inherit, never theme defaults.
          inherit(rule->style);
        }
      }
      for (auto& [name, value] : e->variables_) {
        vars[name] = value;
      }
      if (e != &target) {
        inherit(e->css_);
      }
    }
    target.css_.apply(style);
    if (target.inlineImage_) {
      image = target.inlineImage_.get();
    }
    if (image) {
      auto value = image->value;
      for (size_t depth = 0; value.starts_with("var(") && value.ends_with(')'); ++depth) {
        auto name = value.substr(4, value.size() - 5);
        if (depth >= vars.size() || !vars.contains(name)) {
          value.clear();
          break;
        }
        value = vars.at(name);
      }
      if (!images_) {
        throw std::logic_error("Bind a resource loader for background-image");
      }
      if (target.imageRevision_ != revision_ || target.imageBase_ != image->sourceUri
        || target.imageValue_ != value) {
        target.image_ = value.empty() ? graphics::ImageResource{} : images_(*image, value);
        target.imageRevision_ = revision_;
        target.imageBase_ = image->sourceUri;
        target.imageValue_ = value;
      }
      style.backgroundImage = target.image_;
    } else {
      target.image_.reset();
      target.imageRevision_ = 0;
    }
    if (target.font_) {
      return;
    }
    auto font = [&](const auto& sheet) {
      if (sheet->source.font) {
        style.font.family =
          sheet->source.font(style.font.family, style.font.bold, style.font.italic);
      }
    };
    for (auto& sheet : attached_) {
      font(sheet);
    }
    for (auto& sheet : documentStyles_) font(sheet);
    if (scope) {
      for (auto& sheet : scope->scoped_) {
        font(sheet);
      }
    }
  }

  bool Context::focusAffectsLayout(const Element* e) const {
    if (!e) {
      return false;
    }
    auto affects = [](auto& sheet) {
      for (auto& rule : sheet->rules) {
        auto& s = rule.style;
        if (rule.pseudo.starts_with(":focus")
          && (s.padding || s.margin || s.width || s.height || s.gap || s.scrollX || s.scrollY || s.scrollbarWidth || s.scrollbarSize || s.fontSize
            || s.bold || s.italic || s.family
            || std::ranges::any_of(s.frame.sides, [](const detail::Line& line) {
                 return line.width || line.style;
               }))) {
          return true;
        }
      }
      return false;
    };
    if ((local_ && affects(local_)) || std::ranges::any_of(attached_, affects) || std::ranges::any_of(documentStyles_, affects)) {
      return true;
    }
    for (; e; e = e->parent_) {
      if (std::ranges::any_of(e->scoped_, affects)) {
        return true;
      }
    }
    return false;
  }
}  // namespace ladybyte::ui
