#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/detail/number.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <span>
#include <sstream>
#include <stdexcept>

namespace ladybyte::ui {
  namespace {
    float length(std::string_view value) {
      if (value == "0") {
        return 0;
      }
      if (value.ends_with("px")) {
        value.remove_suffix(2);
        float number{};
        if (css::detail::number(value, number) && number >= 0) {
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

  }

  namespace detail {
    void mergeFrame(Frame& dest, const Frame& src) {
      for (size_t i = 0; i < 4; ++i) {
        mergeLine(dest.sides[i], src.sides[i]);
        if (src.corners[i]) dest.corners[i] = src.corners[i];
      }
      mergeLine(dest.outline, src.outline);
      if (src.offset) dest.offset = src.offset;
    }

    void BasicCssStyle::inheritText(const BasicCssStyle& src) {
      if (src.foreground) foreground = src.foreground;
      if (src.family) family = src.family;
      if (src.fontSize) fontSize = src.fontSize;
      if (src.bold) bold = src.bold;
      if (src.italic) italic = src.italic;
      if (src.direction) direction = src.direction;
    }

    void BasicCssStyle::merge(const BasicCssStyle& src) {
      inheritText(src);
      if (src.background) background = src.background;
      if (src.placeholder) placeholder = src.placeholder;
      if (src.width) width = src.width;
      if (src.height) height = src.height;
      if (src.gap) gap = src.gap;
      if (src.padding) padding = src.padding;
      if (src.margin) margin = src.margin;
      mergeFrame(frame, src.frame);
    }

    bool applyBasicDeclaration(BasicCssStyle& style, const css::Node& declaration) {
      const auto& key = declaration.name;
      const auto& value = declaration.value;
      if (key == "direction") {
        auto word = value;
        for (auto& c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (word == "ltr" || word == "rtl")
          style.direction = word == "rtl" ? Direction::RightToLeft : Direction::LeftToRight;
        else if (word != "inherit" && word != "initial" && word != "unset")
          throw std::invalid_argument("Expected direction: ltr or rtl");
        // CSS-wide values are resolved in the cascade using the parent.
      } else if (key == "font-family") style.family = value;
      else if (key == "color") style.foreground = color(value);
      else if (key == "placeholder-color") style.placeholder = color(value);
      else if (key == "background-color" || key == "background") style.background = color(value);
      else if (key.starts_with("border") || key.starts_with("outline")) frameDeclaration(style.frame, key, value);
      else if (key == "gap") style.gap = length(value);
      else if (key == "padding") style.padding = edges(value);
      else if (key == "margin") style.margin = edges(value);
      else if (key == "width") style.width = length(value);
      else if (key == "height") style.height = length(value);
      else if (key == "font-size") {
        style.fontSize = length(value);
        if (*style.fontSize == 0) throw std::invalid_argument("Font size must be positive");
      } else if (key == "font-weight" && (value == "normal" || value == "bold")) style.bold = value == "bold";
      else if (key == "font-style" && (value == "normal" || value == "italic")) style.italic = value == "italic";
      else return false;
      return true;
    }

    bool supportsBasicDeclaration(std::string_view key) {
      constexpr std::string_view properties[] = {"direction", "font-family", "color", "placeholder-color",
        "background-color", "background", "gap", "padding", "margin", "width", "height",
        "font-size", "font-weight", "font-style", "outline", "outline-width", "outline-color",
        "outline-style", "outline-offset", "border", "border-width", "border-color", "border-style",
        "border-radius", "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius",
        "border-bottom-left-radius"};
      if (std::ranges::contains(properties,key)) return true;
      constexpr std::string_view sides[] = {"border-top", "border-right", "border-bottom", "border-left"};
      for (auto side : sides) if (key.starts_with(side)) {
        auto suffix = key.substr(side.size());
        return suffix.empty() || suffix == "-width" || suffix == "-style" || suffix == "-color";
      }
      return false;
    }

    void resetBasicDeclaration(BasicCssStyle& dest, const BasicCssStyle& base, std::string_view key) {
      if (key == "direction") dest.direction = base.direction;
      else if (key == "font-family") dest.family = base.family;
      else if (key == "color") dest.foreground = base.foreground;
      else if (key == "placeholder-color") dest.placeholder = base.placeholder;
      else if (key == "background" || key == "background-color") dest.background = base.background;
      else if (key == "gap") dest.gap = base.gap;
      else if (key == "padding") dest.padding = base.padding;
      else if (key == "margin") dest.margin = base.margin;
      else if (key == "width") dest.width = base.width;
      else if (key == "height") dest.height = base.height;
      else if (key == "font-size") dest.fontSize = base.fontSize;
      else if (key == "font-weight") dest.bold = base.bold;
      else if (key == "font-style") dest.italic = base.italic;
      else {
        auto resetLine = [](Line& line, const Line& from, std::string_view suffix) {
          if (suffix.empty()) line = from;
          else if (suffix == "-width") line.width = from.width;
          else if (suffix == "-style") line.style = from.style;
          else if (suffix == "-color") { line.color = from.color; line.currentColor = from.currentColor; }
        };
        if (key == "outline-offset") dest.frame.offset = base.frame.offset;
        else if (key.starts_with("outline")) resetLine(dest.frame.outline,base.frame.outline,key.substr(7));
        else if (key == "border-radius") dest.frame.corners = base.frame.corners;
        else if (key.starts_with("border")) {
          constexpr std::string_view corners[] = {"border-top-left-radius", "border-top-right-radius",
            "border-bottom-right-radius", "border-bottom-left-radius"};
          constexpr std::string_view sides[] = {"border-top", "border-right", "border-bottom", "border-left"};
          for (size_t i=0; i<4; ++i) {
            if (key == corners[i]) { dest.frame.corners[i] = base.frame.corners[i]; return; }
            if (key.starts_with(sides[i])) { resetLine(dest.frame.sides[i],base.frame.sides[i],key.substr(sides[i].size())); return; }
          }
          for (size_t i=0; i<4; ++i) resetLine(dest.frame.sides[i],base.frame.sides[i],key.substr(6));
        }
      }
    }

    void applyComputedBasicDeclaration(BasicCssStyle& style, const BasicCssStyle& inheritedText,
        const BasicCssStyle& parent, const css::Node& declaration, std::optional<std::string> value) {
      BasicCssStyle initial;
      initial.background = Color{0,0,0,0};
      initial.padding = Insets{};
      initial.margin = Insets{};
      initial.gap = 0;
      initial.bold = false;
      initial.italic = false;
      initial.direction = Direction::LeftToRight;
      Line line{3.f,BorderStyle::None,{},true};
      initial.frame.sides.fill(line);
      initial.frame.corners.fill(0.f);
      initial.frame.outline = line;
      initial.frame.offset = 0;
      auto unset = initial;
      // Text inherited from an unstyled parent uses native defaults.
      unset.foreground = inheritedText.foreground;
      unset.family = inheritedText.family;
      unset.fontSize = inheritedText.fontSize;
      unset.bold = inheritedText.bold;
      unset.italic = inheritedText.italic;
      unset.direction = parent.direction;
      if (value) {
        std::string word = *value;
        for (auto& c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (word == "initial") { resetBasicDeclaration(style, initial, declaration.name); return; }
        if (word == "inherit") { resetBasicDeclaration(style, parent, declaration.name); return; }
        if (word == "unset") { resetBasicDeclaration(style, unset, declaration.name); return; }
        if (!value->empty()) try {
          auto next = style;
          auto computed = declaration;
          computed.value = std::move(*value);
          if (computed.name == "font-family") {
            // Match the resource adapter's first-family projection after
            // substitution, without splitting a comma inside a quoted name.
            auto tokens = css::lex(computed.value);
            if (!tokens) throw std::invalid_argument("Invalid font family");
            for (const auto& token : *tokens) if (token.kind == css::TokenKind::Comma) {
              computed.value.resize(token.range.begin.offset);
              break;
            }
            auto start = computed.value.find_first_not_of(" \t\r\n\f");
            if (start == std::string::npos) throw std::invalid_argument("Invalid font family");
            computed.value = computed.value.substr(start,computed.value.find_last_not_of(" \t\r\n\f")-start+1);
            if (computed.value.size() >= 2 && (computed.value.front() == '"' || computed.value.front() == '\'')
              && computed.value.front() == computed.value.back())
              computed.value = computed.value.substr(1,computed.value.size()-2);
          }
          if (applyBasicDeclaration(next, computed)) { style = std::move(next); return; }
        } catch (const std::invalid_argument&) { }
      }
      // A winning invalid var() declaration computes to unset, not to a
      // lower-specificity declaration. Preserve unrelated longhands.
      resetBasicDeclaration(style, unset, declaration.name);
    }

    CssSelector parseSelector(std::string_view selector) {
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
      {"separator", Type::Separator},
      {"div", Type::Div},
      {"span", Type::Span},
      {"address", Type::Address},
      {"article", Type::Article},
      {"aside", Type::Aside},
      {"footer", Type::Footer},
      {"header", Type::Header},
      {"hgroup", Type::Hgroup},
      {"main", Type::Main},
      {"nav", Type::Nav},
      {"section", Type::Section},
      {"search", Type::Search},
      {"figure", Type::Figure},
      {"figcaption", Type::Figcaption}};
      CssSelector rule;
      auto colon = selector.find(':');
      rule.selector = std::string(selector.substr(0, colon));
      if (colon != std::string::npos) {
        rule.pseudo = std::string(selector.substr(colon));
        if (rule.pseudo != ":root" && rule.pseudo != ":focus" && rule.pseudo != ":focus-visible"
          && rule.pseudo != ":focus-within") {
          throw std::invalid_argument("Unsupported selector: " + std::string(selector));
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
        // The native Context is the logical document; its root is also the
        // CSS html element. Do not make a synthetic second window/root.
        if (key == "html") {
          ++rule.rank;
          return rule;
        }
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
      return rule;
    }

    bool CssSelector::matches(Type kind, std::string_view id, const std::vector<std::string>& classes,
      bool root, State state) const {
      return (selector != "html" || root) && !(type && *type != kind)
        && (!selector.starts_with('#') || id == std::string_view(selector).substr(1))
        && (!selector.starts_with('.') || std::ranges::find(classes, std::string_view(selector).substr(1)) != classes.end())
        && (pseudo != ":root" || root) && (pseudo != ":focus" || state.focused)
        && (pseudo != ":focus-visible" || state.focusVisible) && (pseudo != ":focus-within" || state.focusWithin);
    }
  }
}
