#include <ladybyte/css.h>
#include <ladybyte/ui/context.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <ranges>
#include <sstream>

namespace ladybyte::ui {
  namespace {

    float length(std::string_view value) {
      if (value == "0") {
        return 0;
      }
      if (value.ends_with("px")) {
        value.remove_suffix(2);
        float number{};
        auto end = value.data() + value.size();
        auto [ptr, error] = std::from_chars(value.data(), end, number);
        if (error == std::errc{} && ptr == end && std::isfinite(number) && number >= 0) {
          return number;
        }
      }
      throw std::invalid_argument("Expected nonnegative CSS pixels");
    }

    Insets edges(const std::string& value) {
      std::istringstream input(value);
      std::vector<float> parts;
      for (std::string part; input >> part;) {
        parts.push_back(length(part));
      }
      if (parts.empty() || parts.size() > 4) {
        throw std::invalid_argument("Expected one to four CSS lengths");
      }
      float top = parts[0], right = parts.size() > 1 ? parts[1] : top;
      return {parts.size() == 4 ? parts[3] : right, top, right, parts.size() > 2 ? parts[2] : top};
    }

    Color color(std::string_view value) {
      if (value == "transparent") {
        return {0, 0, 0, 0};
      }
      if (value == "red") {
        return {255, 0, 0};
      }
      if (value == "blue") {
        return {0, 0, 255};
      }
      if (value == "green") {
        return {0, 128, 0};
      }
      if (value == "black") {
        return {0, 0, 0};
      }
      if (value == "white") {
        return {255, 255, 255};
      }
      if (!value.starts_with('#')) {
        throw std::invalid_argument("Expected hexadecimal CSS color");
      }
      value.remove_prefix(1);
      if (value.size() < 3 || value.size() > 8 || value.size() == 5 || value.size() == 7) {
        throw std::invalid_argument("Invalid CSS color length");
      }
      auto width = value.size() <= 4 ? 1 : 2;
      Color result{};
      for (auto* channel : {&result.red, &result.green, &result.blue, &result.alpha}) {
        if (value.empty()) {
          break;
        }
        auto end = value.data() + width;
        unsigned number{};
        auto [ptr, error] = std::from_chars(value.data(), end, number, 16);
        if (error != std::errc{} || ptr != end) {
          throw std::invalid_argument("Invalid hexadecimal CSS color");
        }
        *channel = static_cast<std::uint8_t>(width == 1 ? number * 17 : number);
        value.remove_prefix(width);
      }
      return result;
    }

    using detail::Line;

    std::optional<BorderStyle> lineStyle(std::string_view word) {
      if (word == "none") {
        return BorderStyle::None;
      }
      if (word == "hidden") {
        return BorderStyle::Hidden;
      }
      if (word == "solid") {
        return BorderStyle::Solid;
      }
      if (word == "dashed") {
        return BorderStyle::Dashed;
      }
      if (word == "dotted") {
        return BorderStyle::Dotted;
      }
      return {};
    }

    float lineWidth(std::string_view word) {
      if (word == "thin") {
        return 1;
      }
      if (word == "medium") {
        return 3;
      }
      if (word == "thick") {
        return 5;
      }
      return length(word);
    }

    void mergeLine(Line& dest, const Line& src) {
      if (src.width) {
        dest.width = src.width;
      }
      if (src.style) {
        dest.style = src.style;
      }
      if (src.color || src.currentColor) {
        dest.color = src.color;
        dest.currentColor = src.currentColor;
      }
    }

    Line parseLine(std::string_view property, std::span<const std::string> words) {
      Line line;
      for (const auto& word : words) {
        auto style = lineStyle(word);
        bool width = word == "thin" || word == "medium" || word == "thick" || word == "0"
          || word.ends_with("px");
        if ((property.empty() || property == "style") && style && !line.style) {
          line.style = *style;
        } else if ((property.empty() || property == "width") && width && !line.width) {
          line.width = lineWidth(word);
        } else if ((property.empty() || property == "color") && !line.color && !line.currentColor) {
          if (word == "currentcolor") {
            line.currentColor = true;
          } else {
            line.color = color(word);
          }
        } else {
          throw std::invalid_argument("Invalid or repeated line component");
        }
      }
      if (property.empty()) {
        if (!line.width) {
          line.width = 3.f;
        }
        if (!line.style) {
          line.style = BorderStyle::None;
        }
        if (!line.color) {
          line.currentColor = true;
        }
      }
      return line;
    }

    void frameDeclaration(detail::Frame& frame, std::string_view key, const std::string& value) {
      std::istringstream input(value);
      std::vector<std::string> words;
      for (std::string word; input >> word;) {
        for (char& c : word) {
          if (c >= 'A' && c <= 'Z') {
            c += 'a' - 'A';
          }
        }
        words.push_back(word);
      }
      if (words.empty() || words.size() > 4) {
        throw std::invalid_argument("Invalid frame value count");
      }
      if (key == "outline-offset") {
        std::string_view v = words.front();
        if (words.size() != 1 || v.starts_with("--")) {
          throw std::invalid_argument("Invalid outline offset");
        }
        frame.offset = v.starts_with('-') ? -length(v.substr(1)) : length(v);
        return;
      }
      if (key == "outline" || key == "outline-width" || key == "outline-style"
        || key == "outline-color") {
        auto line = parseLine(key == "outline" ? std::string_view{} : key.substr(8), words);
        if (line.style == BorderStyle::Hidden) {
          throw std::invalid_argument("Invalid outline style");
        }
        mergeLine(frame.outline, line);
        return;
      }
      if (key == "border") {
        frame.sides.fill(parseLine({}, words));
        return;
      }
      if (!key.starts_with("border-")) {
        throw std::invalid_argument("Unknown frame property");
      }
      key.remove_prefix(7);
      constexpr std::string_view corners[] = {"top-left-radius",
        "top-right-radius",
        "bottom-right-radius",
        "bottom-left-radius"};
      constexpr std::string_view sides[] = {"top", "right", "bottom", "left"};
      for (size_t i = 0; i < 4; ++i) {
        if (key == corners[i] && words.size() == 1) {
          frame.corners[i] = length(words.front());
          return;
        }
        if (key == sides[i]) {
          frame.sides[i] = parseLine({}, words);
          return;
        }
        if (key.starts_with(sides[i]) && key.substr(sides[i].size()).starts_with('-')) {
          auto property = key.substr(sides[i].size() + 1);
          if (property == "width" || property == "style" || property == "color") {
            mergeLine(frame.sides[i], parseLine(property, words));
            return;
          }
        }
      }
      if (key != "radius" && key != "width" && key != "style" && key != "color") {
        throw std::invalid_argument("Unknown border property");
      }
      for (size_t i = 0; i < 4; ++i) {
        auto index = i < words.size() ? i : i % 2;
        if (words.size() == 1) {
          index = 0;
        }
        if (key == "radius") {
          frame.corners[i] = length(words[index]);
        } else {
          mergeLine(frame.sides[i], parseLine(key, {&words[index], 1}));
        }
      }
    }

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
        } else if (key == "font-family") {
          style.family = value;
        } else if (key == "color") {
          style.foreground = color(value);
        } else if (key == "placeholder-color") {
          style.placeholder = color(value);
        } else if (key == "background-color" || key == "background") {
          style.background = color(value);
        } else if (key.starts_with("border") || key.starts_with("outline")) {
          frameDeclaration(style.frame, key, value);
        } else if (key == "gap") {
          style.gap = length(value);
        } else if (key == "padding") {
          style.padding = edges(value);
        } else if (key == "margin") {
          style.margin = edges(value);
        } else if (key == "width") {
          style.width = length(value);
        } else if (key == "height") {
          style.height = length(value);
        } else if (key == "font-size") {
          style.fontSize = length(value);
          if (*style.fontSize == 0) {
            throw std::invalid_argument("Font size must be positive");
          }
        } else if (key == "font-weight" && (value == "normal" || value == "bold")) {
          style.bold = value == "bold";
        } else if (key == "font-style" && (value == "normal" || value == "italic")) {
          style.italic = value == "italic";
        } else if (key == "overflow"
          && (value == "scroll" || value == "auto" || value == "hidden")) {
          style.scrollable = value != "hidden";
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
    for (size_t i = 0; i < 4; ++i) {
      mergeLine(s.frame.sides[i], frame.sides[i]);
      if (frame.corners[i]) {
        s.frame.corners[i] = frame.corners[i];
      }
    }
    mergeLine(s.frame.outline, frame.outline);
    if (frame.offset) {
      s.frame.offset = frame.offset;
    }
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
    if (scrollable) {
      s.scrollable = *scrollable;
    }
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
      struct Rule {
          std::string selector, pseudo;
          std::optional<Type> type;
          int rank{};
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

        static constexpr std::pair<std::string_view, Type> types[] = {{"element", Type::Element},
          {"panel", Type::Panel},
          {"toolbar", Type::Toolbar},
          {"label", Type::Label},
          {"canvas", Type::Canvas},
          {"image", Type::Image},
          {"textinput", Type::TextInput},
          {"textarea", Type::TextArea},
          {"scrollbar", Type::ScrollBar},
          {"button", Type::Button},
          {"checkbox", Type::CheckBox},
          {"radiobutton", Type::RadioButton},
          {"switch", Type::Switch},
          {"slider", Type::Slider},
          {"spinbox", Type::SpinBox},
          {"combobox", Type::ComboBox},
          {"select", Type::Select},
          {"colorpicker", Type::ColorPicker},
          {"datepicker", Type::DatePicker},
          {"progressbar", Type::ProgressBar},
          {"separator", Type::Separator}};
        for (auto& node : source.sheet->rules) {
          if (node.kind != css::NodeKind::StyleRule) {
            throw std::invalid_argument("Expected CSS style rule");
          }
          Rule rule;
          auto colon = node.name.find(':');
          rule.selector = node.name.substr(0, colon);
          if (colon != std::string::npos) {
            rule.pseudo = node.name.substr(colon);
            if (rule.pseudo != ":root" && rule.pseudo != ":focus" && rule.pseudo != ":focus-visible"
              && rule.pseudo != ":focus-within") {
              throw std::invalid_argument("Unsupported selector: " + node.name);
            }
            rule.rank = 10;
          }
          auto& key = rule.selector;
          if (key.starts_with('.') || key.starts_with('#')) {
            if (key.size() == 1
              || key.find_first_not_of(
                   "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",
                   1)
                != key.npos) {
              throw std::invalid_argument("Invalid selector: " + key);
            }
            rule.rank += key.front() == '#' ? 100 : 10;
          } else if (!key.empty() && key != "*") {
            for (auto [name, type] : types) {
              if (name == key) {
                rule.type = type;
              }
            }
            if (!rule.type) {
              throw std::invalid_argument("Unsupported selector: " + key);
            }
            ++rule.rank;
          }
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
          auto& key = rule.selector;
          auto& pseudo = rule.pseudo;
          if ((rule.type && *rule.type != e->type_)
            || (key.starts_with('#') && e->id_ != key.substr(1))
            || (key.starts_with('.') && !std::ranges::contains(e->classes_, key.substr(1)))
            || (pseudo == ":root" && e->parent_) || (pseudo == ":focus" && !state.focused)
            || (pseudo == ":focus-visible" && !state.focusVisible)
            || (pseudo == ":focus-within" && !state.focusWithin)) {
            continue;
          }
          matches.push_back(&rule);
        }
      };
      if (local_) {
        collect(local_);
      }
      for (auto& sheet : attached_) {
        collect(sheet);
      }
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
          && (s.padding || s.margin || s.width || s.height || s.gap || s.scrollable || s.fontSize
            || s.bold || s.italic || s.family
            || std::ranges::any_of(s.frame.sides, [](const Line& line) {
                 return line.width || line.style;
               }))) {
          return true;
        }
      }
      return false;
    };
    if ((local_ && affects(local_)) || std::ranges::any_of(attached_, affects)) {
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
