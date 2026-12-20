#include <ladybyte/css.h>
#include <ladybyte/ui/context.h>

#include <charconv>
#include <cmath>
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

    void applyDeclarations(detail::CssStyle& style, const css::Node& rule) {
      for (const auto& declaration : rule.children) {
        if (declaration.kind != css::NodeKind::Declaration || declaration.important) {
          throw std::invalid_argument("Expected simple CSS declarations without priority");
        }
        const auto& key = declaration.name;
        const auto& value = declaration.value;
        if (key == "color") {
          style.foreground = color(value);
        } else if (key == "background-color" || key == "background") {
          style.background = color(value);
        } else if (key == "border-color") {
          style.border = color(value);
        } else if (key == "border-radius") {
          style.radius = length(value);
        } else if (key == "border-width") {
          style.borderWidth = length(value);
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
    if (foreground) {
      s.foreground = *foreground;
    }
    if (background) {
      s.background = *background;
    }
    if (border) {
      s.border = *border;
    }
    if (radius) {
      s.radius = *radius;
    }
    if (borderWidth) {
      s.borderWidth = *borderWidth;
    }
    if (gap) {
      s.gap = *gap;
    }
    if (padding) {
      s.padding = *padding;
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
    applyDeclarations(next, parsed->rules.front());
    css_ = next;
    invalidateLayout();
  }

  void Context::setStyleSheet(std::string_view source) {
    auto parsed = css::parse(source);
    if (!parsed) {
      throw std::invalid_argument(parsed.error().message);
    }
    static constexpr std::pair<std::string_view, Type> types[] = {{"element", Type::Element},
      {"panel", Type::Panel},
      {"toolbar", Type::Toolbar},
      {"label", Type::Label},
      {"button", Type::Button},
      {"checkbox", Type::CheckBox},
      {"radiobutton", Type::RadioButton},
      {"switch", Type::Switch},
      {"slider", Type::Slider},
      {"spinbox", Type::SpinBox},
      {"combobox", Type::ComboBox},
      {"progressbar", Type::ProgressBar},
      {"separator", Type::Separator}};
    NamedRules classes, ids;
    decltype(styles_) next;
    // Apply universal selectors before type selectors regardless of source order.
    for (bool universal : {true, false}) {
      for (auto& rule : parsed->rules) {
        if (rule.kind != css::NodeKind::StyleRule) {
          throw std::invalid_argument("Expected CSS style rule");
        }
        if ((rule.name == "*") != universal) {
          continue;
        }
        if ((rule.name.starts_with('.') || rule.name.starts_with('#')) && rule.name.size() > 1
          && rule.name.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",
               1)
            == std::string::npos) {
          auto& rules = rule.name.front() == '.' ? classes : ids;
          applyDeclarations(rules.emplace_back(rule.name.substr(1), detail::CssStyle{}).second,
            rule);
          continue;
        }
        bool matched = false;
        for (auto [name, type] : types) {
          if (universal || name == rule.name) {
            applyDeclarations(next[type], rule);
            matched = true;
          }
        }
        if (!matched) {
          throw std::invalid_argument("Unsupported selector: " + rule.name);
        }
      }
    }
    classes_ = std::move(classes);
    ids_ = std::move(ids);
    styles_ = std::move(next);
    layoutDirty_ = paintDirty_ = true;
  }
}  // namespace ladybyte::ui
