#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/variables.h>
#include <ladybyte/css/detail/number.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>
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

    namespace {
      constexpr float Insets::* edgeFields[] = {&Insets::left,&Insets::top,&Insets::right,&Insets::bottom};
      constexpr std::string_view edgeNames[] = {"left","top","right","bottom"};
      void mergeEdges(std::optional<Insets>& dest, std::array<bool,4>& destSet,
                      const std::optional<Insets>& source, const std::array<bool,4>& sourceSet) {
        if (!source) return;
        if (!dest) dest = Insets{};
        for (size_t i=0;i<4;i++) if (sourceSet[i]) {
          (*dest).*edgeFields[i] = (*source).*edgeFields[i];
          destSet[i] = true;
        }
      }
      Insets resolvedEdges(const std::optional<Insets>& value, const std::array<bool,4>& mask, Insets base) {
        if (value) for (size_t i=0;i<4;i++) if (mask[i]) base.*edgeFields[i] = (*value).*edgeFields[i];
        return base;
      }
    }
    Insets BasicCssStyle::resolvedPadding(Insets base) const { return resolvedEdges(padding,paddingSet,base); }
    Insets BasicCssStyle::resolvedMargin(Insets base) const { return resolvedEdges(margin,marginSet,base); }
    Constraints BasicCssStyle::resolvedConstraints(Constraints base) const {
      auto axis = [](float& min, float& max, std::optional<float> lo, std::optional<float> hi, std::optional<float> size) {
        min = lo.value_or(min);
        max = std::max(min,hi.value_or(max));
        if (size) min = max = std::clamp(*size,min,max);
      };
      // A declared width/height historically overrides imperative size limits;
      // explicit CSS min/max constrain it.
      if (width) { base.min.width=0; base.max.width=unbounded; }
      if (height) { base.min.height=0; base.max.height=unbounded; }
      axis(base.min.width,base.max.width,minWidth,maxWidth,width);
      if (!height && !minHeight && themeMinimumHeight)
        base.min.height=std::min(maxHeight.value_or(base.max.height),std::max(base.min.height,*themeMinimumHeight));
      axis(base.min.height,base.max.height,minHeight,maxHeight,height);
      return base;
    }

    bool cssWideValue(std::string_view v) {
      std::string word(v);
      for (auto& c:word) if (c>='A' && c<='Z') c+='a'-'A';
      return word=="inherit" || word=="initial" || word=="unset";
    }
    bool logicalDeclaration(std::string_view key) {
      constexpr std::string_view sizes[] = {"inline-size","block-size","min-inline-size","max-inline-size",
        "min-block-size","max-block-size"};
      if (std::ranges::contains(sizes,key)) return true;
      for (auto prefix : {"padding-","margin-","border-"}) if (key.starts_with(prefix)) {
        auto rest=key.substr(std::string_view(prefix).size());
        for (auto axis : {"inline","block"}) {
          auto a=std::string_view(axis);
          if (rest==a || rest==std::string(a)+"-start" || rest==std::string(a)+"-end") return true;
          if (prefix==std::string_view("border-")) {
            for (auto side : {"","-start","-end"}) for (auto part : {"-width","-style","-color"})
              if (rest==std::string(a)+side+part) return true;
          }
        }
        if (prefix==std::string_view("border-"))
          for (auto corner : {"start-start-radius","start-end-radius","end-start-radius","end-end-radius"})
            if (rest==corner) return true;
      }
      return false;
    }

    std::vector<css::Node> physicalDeclarations(const css::Node& node, Direction direction,
                                                 std::optional<std::string> value) {
      auto key=std::string_view(node.name);
      auto make=[&](std::string name,std::string val) {
        auto copy=node; copy.name=std::move(name);copy.value=std::move(val);return copy;
      };
      auto v=value.value_or("");
      if (!logicalDeclaration(key)) return {make(node.name,v)};
      const bool rtl=direction==Direction::RightToLeft;
      const std::string start=rtl?"right":"left", end=rtl?"left":"right";
      if (key.ends_with("-size")) {
        auto axis=key.find("inline")!=std::string_view::npos?"width":"height";
        auto prefix=key.starts_with("min-")?"min-":key.starts_with("max-")?"max-":"";
        return {make(std::string(prefix)+axis,v)};
      }
      auto split=key.find('-')+1;
      std::string prefix(key.substr(0,split));
      auto rest=key.substr(split);
      if (rest.ends_with("-radius")) {
        bool top=rest.starts_with("start-");
        bool inlineStart=rest.substr(top?6:4).starts_with("start-");
        return {make("border-"+std::string(top?"top-":"bottom-")+(inlineStart?start:end)+"-radius",v)};
      }
      const bool inl=rest.starts_with("inline");
      rest.remove_prefix(inl?6:5);
      const std::string a=inl?start:"top", b=inl?end:"bottom";
      if (rest.starts_with("-start")) return {make(prefix+a+std::string(rest.substr(6)),v)};
      if (rest.starts_with("-end")) return {make(prefix+b+std::string(rest.substr(4)),v)};
      // Border-inline/block shorthand sets one complete line for both edges.
      // All other shorthands accept one or two values.
      if ((prefix=="border-" && rest.empty()) || !value || v.empty() || cssWideValue(v))
        return {make(prefix+a+std::string(rest),v),make(prefix+b+std::string(rest),v)};
      std::istringstream input(v); std::string first, second, extra;
      if (!(input>>first)) first="";
      if (!(input>>second)) second=first;
      if (input>>extra) throw std::invalid_argument("Expected one or two logical edge values");
      return {make(prefix+a+std::string(rest),first),make(prefix+b+std::string(rest),second)};
    }

    void BasicCssStyle::inheritText(const BasicCssStyle& src) {
      if (src.foreground) foreground = src.foreground;
      if (src.family) family = src.family;
      if (src.fontSize) fontSize = src.fontSize;
      if (src.bold) bold = src.bold;
      if (src.italic) italic = src.italic;
      if (src.direction) direction = src.direction;
      if (src.listStyleType) listStyleType = src.listStyleType;
    }

    void BasicCssStyle::merge(const BasicCssStyle& src) {
      inheritText(src);
      if (src.background) background = src.background;
      if (src.underline) underline = src.underline;
      if (src.strike) strike = src.strike;
      if (src.placeholder) placeholder = src.placeholder;
      if (src.widthSet || src.width) { width=src.width; widthSet=true; }
      if (src.heightSet || src.height) { height=src.height; heightSet=true; }
      if (src.gap) gap = src.gap;
      if (src.alignSelfSet || src.alignSelf) { alignSelf=src.alignSelf; alignSelfSet=true; }
      if (src.minWidth) minWidth = src.minWidth;
      if (src.maxWidth) maxWidth = src.maxWidth;
      if (src.minHeight) minHeight = src.minHeight;
      if (src.maxHeight) maxHeight = src.maxHeight;
      mergeEdges(padding,paddingSet,src.padding,src.paddingSet);
      mergeEdges(margin,marginSet,src.margin,src.marginSet);
      mergeFrame(frame, src.frame);
    }

    bool applyBasicDeclaration(BasicCssStyle& style, const css::Node& declaration) {
      const auto& key = declaration.name;
      const auto& value = declaration.value;
      if (logicalDeclaration(key)) {
        if (cssWideValue(value)) return true;
        for (const auto& d : physicalDeclarations(declaration,style.direction.value_or(Direction::LeftToRight),value))
          if (!applyBasicDeclaration(style,d)) throw std::invalid_argument("Unsupported logical declaration");
      } else if (key == "direction") {
        auto word = value;
        for (auto& c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (word == "ltr" || word == "rtl")
          style.direction = word == "rtl" ? Direction::RightToLeft : Direction::LeftToRight;
        else if (word != "inherit" && word != "initial" && word != "unset")
          throw std::invalid_argument("Expected direction: ltr or rtl");
        // CSS-wide values are resolved in the cascade using the parent.
      } else if (key == "list-style-type" || key == "list-style") {
        std::string word = value;
        for (auto& c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (word == "none") style.listStyleType = ListStyle::None;
        else if (word == "disc") style.listStyleType = ListStyle::Disc;
        else if (word == "circle") style.listStyleType = ListStyle::Circle;
        else if (word == "square") style.listStyleType = ListStyle::Square;
        else if (word == "decimal") style.listStyleType = ListStyle::Decimal;
        else if (word == "decimal-leading-zero") style.listStyleType = ListStyle::DecimalLeadingZero;
        else if (word == "lower-alpha" || word == "lower-latin") style.listStyleType = ListStyle::LowerAlpha;
        else if (word == "upper-alpha" || word == "upper-latin") style.listStyleType = ListStyle::UpperAlpha;
        else if (word == "lower-roman") style.listStyleType = ListStyle::LowerRoman;
        else if (word == "upper-roman") style.listStyleType = ListStyle::UpperRoman;
        else return false;
      } else if (key == "font-family") style.family = value;
      else if (key == "color") style.foreground = color(value);
      else if (key == "placeholder-color") style.placeholder = color(value);
      else if (key == "background-color" || key == "background") style.background = color(value);
      else if (key.starts_with("border") || key.starts_with("outline")) frameDeclaration(style.frame, key, value);
      else if (key == "gap") style.gap = length(value);
      else if (key == "align-self") {
        auto word=value;
        for(auto& c:word) if(c>='A' && c<='Z') c+='a'-'A';
        if (word=="start" || word=="flex-start") style.alignSelf=Align::Start;
        else if (word=="end" || word=="flex-end") style.alignSelf=Align::End;
        else if (word=="center") style.alignSelf=Align::Center;
        else if (word=="stretch") style.alignSelf=Align::Stretch;
        else if (word=="auto") style.alignSelf.reset();
        else return false;
        style.alignSelfSet=true;
      }
      else if (key == "padding") { style.padding = edges(value); style.paddingSet.fill(true); }
      else if (key == "margin") { style.margin = edges(value); style.marginSet.fill(true); }
      else if (key.starts_with("padding-") || key.starts_with("margin-")) {
        const bool pad=key.starts_with("padding-");
        auto side=key.substr(pad?8:7);
        auto it=std::ranges::find(edgeNames,side);
        if (it==std::end(edgeNames)) return false;
        size_t i=static_cast<size_t>(it-std::begin(edgeNames));
        auto& target=pad?style.padding:style.margin;
        auto& mask=pad?style.paddingSet:style.marginSet;
        if (!target) target=Insets{};
        (*target).*edgeFields[i]=length(value);
        mask[i]=true;
      }
      else if (key == "width") { style.width=value=="auto"?std::nullopt:std::optional(length(value)); style.widthSet=true; }
      else if (key == "height") { style.height=value=="auto"?std::nullopt:std::optional(length(value)); style.heightSet=true; }
      else if (key == "min-width") style.minWidth = value=="auto"?0.f:length(value);
      else if (key == "min-height") style.minHeight = value=="auto"?0.f:length(value);
      else if (key == "max-width") style.maxWidth = value=="none"?unbounded:length(value);
      else if (key == "max-height") style.maxHeight = value=="none"?unbounded:length(value);
      else if (key == "font-size") {
        style.fontSize = length(value);
        if (*style.fontSize == 0) throw std::invalid_argument("Font size must be positive");
      } else if (key == "font-weight" && (value == "normal" || value == "bold")) style.bold = value == "bold";
      else if (key == "font-style" && (value == "normal" || value == "italic")) style.italic = value == "italic";
      else if (key == "text-decoration" || key == "text-decoration-line") {
        std::istringstream input(value);
        bool underline = false, strike = false, none = false;
        for (std::string word; input >> word;) {
          if (word == "none" && !none) none = true;
          else if (word == "underline" && !underline) underline = true;
          else if (word == "line-through" && !strike) strike = true;
          else throw std::invalid_argument("Unsupported inline text decoration");
        }
        if ((none && (underline || strike)) || (!none && !underline && !strike))
          throw std::invalid_argument("Invalid text-decoration-line");
        style.underline = underline;
        style.strike = strike;
      }
      else return false;
      return true;
    }

    bool supportsBasicDeclaration(std::string_view key) {
      constexpr std::string_view properties[] = {"direction", "align-self", "font-family", "color", "placeholder-color", "list-style-type", "list-style",
        "background-color", "background", "gap", "padding", "margin", "width", "height",
        "font-size", "font-weight", "font-style", "text-decoration", "text-decoration-line", "outline", "outline-width", "outline-color",
        "outline-style", "outline-offset", "border", "border-width", "border-color", "border-style",
        "border-radius", "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius",
        "border-bottom-left-radius"};
      if (std::ranges::contains(properties,key) || logicalDeclaration(key)) return true;
      for (auto side : edgeNames) if (key=="padding-"+std::string(side) || key=="margin-"+std::string(side)) return true;
      if (key=="min-width" || key=="max-width" || key=="min-height" || key=="max-height") return true;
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
      else if (key == "list-style-type" || key == "list-style") dest.listStyleType = base.listStyleType;
      else if (key == "color") dest.foreground = base.foreground;
      else if (key == "placeholder-color") dest.placeholder = base.placeholder;
      else if (key == "background" || key == "background-color") dest.background = base.background;
      else if (key == "gap") dest.gap = base.gap;
      else if (key == "align-self") {dest.alignSelf=base.alignSelf;dest.alignSelfSet=true;}
      else if (key == "padding") {dest.padding=base.padding;dest.paddingSet=base.paddingSet;}
      else if (key == "margin") {dest.margin=base.margin;dest.marginSet=base.marginSet;}
      else if (key.starts_with("padding-") || key.starts_with("margin-")) {
        const bool pad=key.starts_with("padding-"); auto side=key.substr(pad?8:7);
        auto it=std::ranges::find(edgeNames,side);
        if (it==std::end(edgeNames)) return;
        auto i=static_cast<size_t>(it-std::begin(edgeNames));
        auto& target=pad?dest.padding:dest.margin;
        auto& mask=pad?dest.paddingSet:dest.marginSet;
        const auto& from=pad?base.padding:base.margin;
        if (!target) target=Insets{};
        (*target).*edgeFields[i]=from.value_or(Insets{}).*edgeFields[i];
        mask[i]=true;
      }
      else if (key == "width") { dest.width=base.width; dest.widthSet=true; }
      else if (key == "height") { dest.height=base.height; dest.heightSet=true; }
      else if (key == "min-width") dest.minWidth = base.minWidth;
      else if (key == "min-height") dest.minHeight = base.minHeight;
      else if (key == "max-width") dest.maxWidth = base.maxWidth;
      else if (key == "max-height") dest.maxHeight = base.maxHeight;
      else if (key == "font-size") dest.fontSize = base.fontSize;
      else if (key == "font-weight") dest.bold = base.bold;
      else if (key == "font-style") dest.italic = base.italic;
      else if (key == "text-decoration" || key == "text-decoration-line") { dest.underline = base.underline; dest.strike = base.strike; }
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
      initial.paddingSet.fill(true);
      initial.marginSet.fill(true);
      initial.minWidth=initial.minHeight=0.f;
      initial.maxWidth=initial.maxHeight=unbounded;
      initial.gap = 0;
      initial.bold = false;
      initial.italic = false;
      initial.underline = initial.strike = false;
      initial.direction = Direction::LeftToRight;
      initial.listStyleType = ListStyle::Disc;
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
      unset.listStyleType = inheritedText.listStyleType;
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

    void applyLogicalDeclaration(BasicCssStyle& style, const BasicCssStyle& inherited,
        const BasicCssStyle& parent, const css::Node& node, std::optional<std::string> value,
        Direction direction) {
      // Validate the entire shorthand after var() substitution, so a malformed
      // second edge does not leave the first edge partially applied.
      std::vector<css::Node> mapped;
      try {
        mapped=physicalDeclarations(node,direction,value);
        if (value && !cssWideValue(*value)) {
          BasicCssStyle probe;
          for (auto& d : mapped) if (!applyBasicDeclaration(probe,d))
            throw std::invalid_argument("Unsupported logical declaration");
        }
      } catch (const std::invalid_argument&) {
        value.reset();
        mapped=physicalDeclarations(node,direction,{});
      }
      for (auto& d : mapped)
        applyComputedBasicDeclaration(style,inherited,parent,d,value?std::optional(d.value):std::nullopt);
    }

    namespace {
    void resolveSelectorType(CompoundSelector& arm, std::string name) {
      static constexpr std::pair<std::string_view, Type> types[] = {{"element", Type::Element},
      {"panel", Type::Panel},
      {"toolbar", Type::Toolbar},
      {"label", Type::Label},
      {"canvas", Type::Canvas},
      {"image", Type::Image}, {"picture", Type::Picture},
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
      {"fileinput", Type::FileInput},
      {"colorpicker", Type::ColorPicker},
      {"datepicker", Type::DatePicker},
      {"progressbar", Type::ProgressBar},
      {"form", Type::Form}, {"fieldset", Type::Fieldset}, {"legend", Type::Legend}, {"output", Type::Output}, {"meter", Type::Meter},
      {"portal",Type::Portal},{"popup",Type::Popup},{"popover",Type::Popup},{"dialog",Type::Dialog},{"table",Type::Table},{"caption",Type::Caption},{"colgroup",Type::Colgroup},{"col",Type::Col},
      {"thead",Type::Thead},{"tbody",Type::Tbody},{"tfoot",Type::Tfoot},{"tr",Type::Tr},{"th",Type::Th},{"td",Type::Td},
      {"details",Type::Details},{"summary",Type::Summary},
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
      {"figcaption", Type::Figcaption},
      {"window", Type::Window},
      {"body", Type::Body},
      {"h1", Type::H1},
      {"h2", Type::H2},
      {"h3", Type::H3},
      {"h4", Type::H4},
      {"h5", Type::H5},
      {"h6", Type::H6},
      {"p", Type::P},
      {"pre", Type::Pre},
      {"blockquote", Type::Blockquote},
      {"br", Type::Br},
      {"hr", Type::Hr}, {"ul", Type::Ul}, {"ol", Type::Ol}, {"li", Type::Li},
      {"menu", Type::ListMenu}, {"listmenu", Type::ListMenu}, {"dl", Type::Dl}, {"dt", Type::Dt}, {"dd", Type::Dd}};
      for(auto& c:name)if(c>='A'&&c<='Z')c+='a'-'A';
      arm.typeName=std::move(name);
      ++arm.rank[2];
      if(arm.typeName=="html") return; // the Context root is the logical document
      for(auto [key,type]:types)if(key==arm.typeName)arm.type=type;
      for(auto tag:core::inlineNames)if(!tag.empty()&&tag==arm.typeName)arm.inlineType=true;
      if(!arm.type&&!arm.inlineType)throw std::invalid_argument("Unsupported selector type: "+arm.typeName);
    }
    bool namesMatch(const CompoundSelector& arm,std::string_view id,
      const std::vector<std::string>& classes) {
      return std::ranges::all_of(arm.ids,[&](const auto& wanted){return id==wanted;})
        && std::ranges::all_of(arm.classes,[&](const auto& wanted){return std::ranges::find(classes,wanted)!=classes.end();});
    }
    } // namespace

    CssSelector parseSelector(std::string_view selector) {
      if(selector.size()>65536)throw std::invalid_argument("CSS selector too long");
      auto tokens=css::lex(selector);
      if(!tokens)throw std::invalid_argument(tokens.error().message);
      using K=css::TokenKind;
      const auto& ts=*tokens;
      CssSelector rule;
      size_t i=0;
      auto trivia=[&](size_t& pos){
        bool whitespace=false;
        while(ts[pos].kind==K::Comment||ts[pos].kind==K::Whitespace) {
          whitespace |= ts[pos].kind==K::Whitespace;
          ++pos;
        }
        return whitespace;
      };
      auto comments=[&]{while(ts[i].kind==K::Comment)++i;};
      auto reject=[&]{throw std::invalid_argument("Unsupported or malformed selector: "+std::string(selector));};
      auto identifier=[&](std::string_view raw) {
        auto decoded=css::identifierName(raw);
        if(!decoded)reject();
        return *decoded;
      };
      ComplexSelector chain;
      while(true) {
        trivia(i);
        CompoundSelector arm;
        bool present=false;
        if(ts[i].kind==K::Identifier) {
          resolveSelectorType(arm,identifier(ts[i++].text));present=true;
        } else if(ts[i].kind==K::Delimiter&&ts[i].text=="*") {
          ++i;present=true;
        }
        comments();
        unsigned count=0;
        while(true) {
          if(ts[i].kind==K::Hash) {
            arm.ids.push_back(identifier(ts[i++].text.substr(1)));
            ++arm.rank[0];
          } else if(ts[i].kind==K::Delimiter && ts[i].text==".") {
            ++i;comments();
            if(ts[i].kind!=K::Identifier)reject();
            arm.classes.push_back(identifier(ts[i++].text));
            ++arm.rank[1];
          } else if(ts[i].kind==K::Colon) {
            ++i;comments();
            if(ts[i].kind!=K::Identifier)reject();
            auto pseudo=identifier(ts[i++].text);
            for(auto& c:pseudo)if(c>='A'&&c<='Z')c+='a'-'A';
            if(pseudo!="root"&&pseudo!="focus"&&pseudo!="focus-visible"&&pseudo!="focus-within"&&pseudo!="scope")reject();
            arm.pseudos.push_back(std::move(pseudo));
            ++arm.rank[1];
          } else break;
          present=true;comments();
          if(++count>256)throw std::invalid_argument("Too many simple selectors");
        }
        if(!present)reject();
        const bool whitespace=trivia(i);
        for(size_t n=0;n<chain.rank.size();++n) chain.rank[n]+=arm.rank[n];
        chain.compounds.push_back(std::move(arm));
        if(chain.compounds.size()>64)throw std::invalid_argument("Too many selector compounds");
        if(ts[i].kind==K::End || ts[i].kind==K::Comma) {
          rule.arms.push_back(std::move(chain));
          if(rule.arms.size()>256)throw std::invalid_argument("Too many selectors in list");
          if(ts[i].kind==K::End)break;
          chain={};
          ++i;
          continue;
        }
        if(ts[i].kind==K::Delimiter && (ts[i].text==">" || ts[i].text=="+" || ts[i].text=="~")) {
          chain.combinators.push_back(ts[i].text==">"?Combinator::Child:
            ts[i].text=="+"?Combinator::AdjacentSibling:Combinator::SubsequentSibling);
          ++i;
        } else if(whitespace) chain.combinators.push_back(Combinator::Descendant);
        else reject();
      }
      return rule;
    }

    bool CompoundSelector::matchesInline(core::InlineTag tag,std::string_view id,
      const std::vector<std::string>& classes) const {
      return pseudos.empty() && (typeName.empty() || (inlineType && typeName==core::inlineTagName(tag)))
        && namesMatch(*this,id,classes);
    }

    bool CompoundSelector::matches(Type kind,std::string_view id,const std::vector<std::string>& classes,
      bool root,State state,bool scope) const {
      if((inlineType&&!type)||(typeName=="html"&&!root)||(type&&*type!=kind)||!namesMatch(*this,id,classes))return false;
      for(const auto& pseudo:pseudos) {
        if(pseudo=="root"&&!root)return false;
        if(pseudo=="scope"&&!scope)return false;
        if(pseudo=="focus"&&!state.focused)return false;
        if(pseudo=="focus-visible"&&!state.focusVisible)return false;
        if(pseudo=="focus-within"&&!state.focusWithin)return false;
      }
      return true;
    }
    std::optional<Specificity> CssSelector::matchingRank(Type kind,std::string_view id,
      const std::vector<std::string>& classes,bool root,State state,std::optional<bool> scope) const {
      std::optional<Specificity> rank;
      for(const auto& arm:arms)if(arm.compounds.size()==1&&arm.compounds.front().matches(kind,id,classes,root,state,scope.value_or(root))&&(!rank||arm.rank>*rank))rank=arm.rank;
      return rank;
    }
    std::optional<Specificity> CssSelector::matchingInlineRank(core::InlineTag tag,std::string_view id,
      const std::vector<std::string>& classes) const {
      std::optional<Specificity> rank;
      for(const auto& arm:arms)if(arm.compounds.size()==1&&arm.compounds.front().matchesInline(tag,id,classes)&&(!rank||arm.rank>*rank))rank=arm.rank;
      return rank;
    }
    std::optional<Specificity> CssSelector::matchingTreeRank(SelectorKey target,
      const SelectorLookup& lookup, SelectorKey scope) const {
      if(!target)return {};
      const auto targetNode=lookup(target);
      auto matches=[&](const CompoundSelector& compound, const SelectorNode& node,SelectorKey key) {
        return node.inlineTag?compound.matchesInline(*node.inlineTag,node.id,node.classes):
          compound.matches(node.type,node.id,node.classes,node.root,node.state,scope?key==scope:node.root);
      };
      std::optional<Specificity> rank;
      for(const auto& arm:arms) {
        if(rank&&arm.rank<=*rank)continue;
        if(arm.compounds.size()==1) {
          if(matches(arm.compounds.front(),targetNode,target))rank=arm.rank;
          continue;
        }
        // Cache each (compound, node) decision: a descendant or general
        // sibling search can revisit the same candidate via different paths.
        std::vector<std::map<SelectorKey,bool,std::less<SelectorKey>>> memo(arm.compounds.size());
        auto match=[&](auto&& self, size_t i, SelectorKey key)->bool {
          if(!key)return false;
          auto& cached=memo[i];
          if(auto found=cached.find(key);found!=cached.end())return found->second;
          const auto node=key==target?targetNode:lookup(key);
          bool yes=matches(arm.compounds[i],node,key);
          if(yes&&i) {
            yes=false;
            if(key!=scope) {
              switch(arm.combinators[i-1]) {
                case Combinator::Child: yes=self(self,i-1,node.parent); break;
                case Combinator::AdjacentSibling: yes=self(self,i-1,node.previousSibling); break;
                case Combinator::Descendant:
                  for(auto parent=node.parent;parent;parent=lookup(parent).parent) {
                    if(self(self,i-1,parent)){yes=true;break;}
                    if(parent==scope)break;
                  }
                  break;
                case Combinator::SubsequentSibling:
                  for(auto sibling=node.previousSibling;sibling;sibling=lookup(sibling).previousSibling) {
                    if(self(self,i-1,sibling)){yes=true;break;}
                    if(sibling==scope)break;
                  }
                  break;
              }
            }
          }
          cached.emplace(key,yes);
          return yes;
        };
        if(!arm.compounds.empty()&&match(match,arm.compounds.size()-1,target)&&(!rank||arm.rank>*rank))
          rank=arm.rank;
      }
      return rank;
    }
    bool CssSelector::hasCombinators() const {
      return std::ranges::any_of(arms,[](const auto& arm){return !arm.combinators.empty();});
    }
    bool CssSelector::hasSiblingCombinators() const {
      return std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.combinators,[](auto relation){
          return relation==Combinator::AdjacentSibling||relation==Combinator::SubsequentSibling;});});
    }
    bool CssSelector::hasStatePseudo() const {
      return std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.compounds,[](const auto& compound){
          return std::ranges::any_of(compound.pseudos,[](const auto& pseudo){
            return pseudo!="root"&&pseudo!="scope";});});});
    }
  }
}
