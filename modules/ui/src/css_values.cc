#include <ladybyte/ui/detail/layer_cascade.h>
#include <ladybyte/ui/detail/registered_css.h>
#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/lexer.h>
#include <ladybyte/css/scope.h>
#include <ladybyte/css/variables.h>
#include <ladybyte/css/detail/number.h>
#include <ladybyte/css/detail/color.h>
#include <ladybyte/css/detail/color_function.h>
#include <ladybyte/css/detail/light_dark.h>
#include <ladybyte/css/detail/color_expression.h>
#include <ladybyte/css/detail/system_color.h>
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/detail/math.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>
#include <ranges>
#include <limits>
#include <span>
#include <sstream>
#include <stdexcept>

namespace ladybyte::ui {
  namespace {
    // Implementation-defined CSS layout range. 2^18 logical pixels keeps
    // substantial headroom below Pango's signed 32-bit fixed-point
    // coordinate range (PANGO_SCALE=1024), and preserves subpixel float
    // precision. Native Window constraints may retain their distinct
    // unbounded sentinel, but calculated geometry is always finite.
    constexpr double cssGeometryMaximum=262144.0;
    constexpr css::detail::MathRange geometryRange{0,cssGeometryMaximum};
    constexpr css::detail::MathRange signedGeometryRange{-cssGeometryMaximum,cssGeometryMaximum};
    // Font sizes also feed rasterization and native control font APIs, not
    // just layout coordinates. Bound CSS-authored positive sizes more
    // tightly, and keep inherited line-height multipliers within a range
    // whose product with any CSS font size fits the geometry range.
    constexpr double cssFontMaximum=1024.0;
    constexpr css::detail::MathRange fontRange{0,cssFontMaximum};
    constexpr css::detail::MathRange lineFactorRange{0,cssGeometryMaximum/cssFontMaximum};
    float length(std::string_view value, const css::detail::LengthContext& references,
        std::optional<css::detail::MathRange> range=geometryRange) {
      using namespace css::detail;
      if (auto parsed=parseLength(value)) {
        if(parsed->value>=0) if(auto resolved=evaluatedLength(value,references,range))return *resolved;
      } else if(auto resolved=evaluatedLength(value,references,range)) {
        // CSS math is range-clamped at computed/used value time.
        return std::max(0.f,*resolved);
      }
      throw std::invalid_argument("Expected nonnegative CSS length with a defined reference");
    }

    // Group whitespace-separated CSS components without splitting spaces,
    // commas, or division operators inside math functions.
    std::vector<std::string> components(std::string_view value,bool slash=false) {
      auto tokens=css::lex(value);
      if(!tokens)throw std::invalid_argument("Invalid CSS value tokens");
      using K=css::TokenKind;
      std::vector<std::string> words;
      size_t start=0,end=0,depth=0;
      bool pending=false;
      auto flush=[&] {
        if(pending)words.emplace_back(value.substr(start,end-start));
        pending=false;
      };
      for(const auto& token:*tokens) {
        if(token.kind==K::End)break;
        if(!depth&&(token.kind==K::Whitespace||token.kind==K::Comment)){flush();continue;}
        if(!depth&&slash&&token.kind==K::Delimiter&&token.text=="/"){flush();words.emplace_back("/");continue;}
        if(!pending){start=token.range.begin.offset;pending=true;}
        end=token.range.end.offset;
        if(token.kind==K::OpenParen)++depth;
        else if(token.kind==K::CloseParen) {
          if(!depth)throw std::invalid_argument("Unexpected CSS closing parenthesis");
          --depth;
        }
      }
      if(depth)throw std::invalid_argument("Unclosed CSS value function");
      flush();return words;
    }

    struct SpacingLength {
      float absolute{};
      std::optional<double> percentage;
      detail::RetainedLength math;
    };
    double percentageFraction(const css::detail::Length& parsed) {
      if(parsed.value<0)throw std::invalid_argument("Expected nonnegative CSS percentage");
      // Keep the parsed double until the final pixel conversion. Rounding
      // 60% to float before multiplying by 400 would produce 240.000015px.
      const double fraction=parsed.value/100.0;
      if(!std::isfinite(fraction)||(fraction==0&&parsed.value!=0))
        throw std::invalid_argument("CSS percentage exceeds supported range");
      return fraction;
    }
    SpacingLength spacingLength(std::string_view value,const css::detail::LengthContext& references,bool retainMixed=false) {
      if(auto parsed=css::detail::parseLength(value);parsed&&parsed->unit==css::detail::LengthUnit::Percent) {
        return {0.f,percentageFraction(*parsed)};
      }
      if(auto math=css::detail::evaluateMath(value,references,retainMixed,geometryRange);math) {
        if(!math->expression.instructions.empty()&&math->kind==css::detail::MathKind::Length)
          return {0.f,{},detail::RetainedLength{std::make_shared<const css::detail::LengthExpression>(std::move(math->expression))}};
        if(math->kind==css::detail::MathKind::Percentage)
          return {0.f,percentageFraction({std::max(0.0,math->value),css::detail::LengthUnit::Percent})};
      }
      return {length(value,references),{}};
    }
    struct SpacingEdges {Insets absolute;detail::PercentageEdges percentages;detail::RetainedEdges math;};
    SpacingEdges edges(const std::string& value, const css::detail::LengthContext& references) {
      std::vector<SpacingLength> parts;
      for (const auto& part:components(value)) {
        parts.push_back(spacingLength(part,references,true));
      }
      if (parts.empty() || parts.size() > 4) {
        throw std::invalid_argument("Expected one to four CSS lengths");
      }
      const auto top=parts[0],right=parts.size()>1?parts[1]:top;
      const auto bottom=parts.size()>2?parts[2]:top,left=parts.size()==4?parts[3]:right;
      return {{left.absolute,top.absolute,right.absolute,bottom.absolute},
        {left.percentage,top.percentage,right.percentage,bottom.percentage},
        {left.math,top.math,right.math,bottom.math}};
    }

    Color paintColor(const detail::ComputedColor& value) {
      const auto rgb=css::detail::projectSrgb(value);
      return {rgb.red,rgb.green,rgb.blue,rgb.alpha};
    }

    void declaredColor(std::optional<Color>& paint,std::optional<detail::ComputedColor>& value,
      bool& current,std::optional<detail::SystemColor>& role,detail::RetainedColor& retained,
      std::string_view source,const css::detail::LengthContext& references,bool dark) {
      auto tree=css::detail::parseColorExpressionTree(source,references,dark);
      if(!tree)throw std::invalid_argument("Invalid or unsupported CSS color");
      current=false;role.reset();retained={};value.reset();paint.reset();
      if(tree->operand) {
        const auto& operand=*tree->operand;
        current=std::holds_alternative<css::detail::CurrentColorOperand>(operand);
        if(const auto* system=std::get_if<detail::SystemColor>(&operand))role=*system;
        if(const auto* literal=std::get_if<detail::ComputedColor>(&operand))value=*literal;
      } else {
        value=css::detail::evaluateColorExpression(*tree,{});
        if(!value)retained.expression=std::make_shared<const css::detail::ColorExpression>(std::move(*tree));
      }
      if(value)paint=paintColor(*value);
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

    float lineWidth(std::string_view word, const css::detail::LengthContext& references) {
      if (word == "thin") {
        return 1;
      }
      if (word == "medium") {
        return 3;
      }
      if (word == "thick") {
        return 5;
      }
      return length(word,references);
    }

    void mergeLine(Line& dest, const Line& src) {
      if (src.width) {
        dest.width = src.width;
      }
      if (src.style) {
        dest.style = src.style;
      }
      if (src.color || src.currentColor || src.systemColor || src.colorExpression) {
        dest.color = src.color;
        dest.colorValue = src.colorValue;
        dest.colorExpression=src.colorExpression;
        dest.currentColor = src.currentColor;
        dest.systemColor = src.systemColor;
        dest.computedSystem=src.computedSystem;
      }
    }

    Line parseLine(std::string_view property, std::span<const std::string> words, const css::detail::LengthContext& references,bool dark) {
      Line line;
      for (const auto& word : words) {
        auto style = lineStyle(word);
        bool width = word == "thin" || word == "medium" || word == "thick" || word == "0"
          || css::detail::evaluatedLength(word,references,geometryRange).has_value();
        if ((property.empty() || property == "style") && style && !line.style) {
          line.style = *style;
        } else if ((property.empty() || property == "width") && width && !line.width) {
          line.width = lineWidth(word,references);
        } else if ((property.empty() || property == "color") && !line.color && !line.currentColor && !line.systemColor && !line.colorExpression) {
          declaredColor(line.color,line.colorValue,line.currentColor,line.systemColor,line.colorExpression,word,references,dark);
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
        if (!line.color && !line.systemColor && !line.colorExpression) {
          line.currentColor = true;
        }
      }
      return line;
    }

    void frameDeclaration(detail::Frame& frame, std::string_view key, const std::string& value, const css::detail::LengthContext& references,bool dark) {
      const auto radiusProperty=key=="border-radius" || key.ends_with("-radius");
      auto words=components(value,radiusProperty);
      for(auto& word:words)for(char& c:word)if(c>='A'&&c<='Z')c+='a'-'A';
      if (radiusProperty) {
        constexpr std::string_view names[]={"border-top-left-radius","border-top-right-radius",
          "border-bottom-right-radius","border-bottom-left-radius"};
        auto assign=[&](size_t i,const std::string& x,const std::string& y) {
          auto h=spacingLength(x,references,true),v=spacingLength(y,references,true);
          frame.corners[i]=h.absolute;
          frame.radiusAxes[i]={h.absolute!=v.absolute?std::optional(v.absolute):std::nullopt,
                             h.percentage,v.percentage,h.math,v.math};
          // An independently authored vertical literal, including zero,
          // must not use the horizontal relative calculation as its fallback.
          if((h.percentage||h.math)&&!v.percentage&&!v.math)frame.radiusAxes[i].vertical=v.absolute;
        };
        if(key=="border-radius") {
          auto slash=std::ranges::find(words,"/");
          size_t hs=slash-words.begin(),vs=slash==words.end()?hs:words.end()-slash-1;
          if(hs<1||hs>4||vs<1||vs>4)throw std::invalid_argument("Invalid border-radius shorthand");
          auto index=[](size_t i,size_t n){return i<n?i:n==1?size_t(0):i%2;};
          for(size_t i=0;i<4;i++)assign(i,words[index(i,hs)],
            words[slash==words.end()?index(i,hs):hs+1+index(i,vs)]);
          return;
        }
        auto corner=std::ranges::find(names,key);
        if(corner==std::end(names)||words.empty()||words.size()>2)
          throw std::invalid_argument("Invalid corner radius");
        assign(corner-std::begin(names),words.front(),words.back());
        return;
      }
      if (words.empty() || words.size() > 4) {
        throw std::invalid_argument("Invalid frame value count");
      }
      if (key == "outline-offset") {
        const auto resolved = css::detail::evaluatedLength(words.front(),references,signedGeometryRange);
        if (words.size() != 1 || !resolved) {
          throw std::invalid_argument("Invalid outline offset");
        }
        frame.offset = *resolved;
        return;
      }
      if (key == "outline" || key == "outline-width" || key == "outline-style"
        || key == "outline-color") {
        auto line = parseLine(key == "outline" ? std::string_view{} : key.substr(8), words,references,dark);
        if (line.style == BorderStyle::Hidden) {
          throw std::invalid_argument("Invalid outline style");
        }
        mergeLine(frame.outline, line);
        return;
      }
      if (key == "border") {
        frame.sides.fill(parseLine({}, words,references,dark));
        return;
      }
      if (!key.starts_with("border-")) {
        throw std::invalid_argument("Unknown frame property");
      }
      key.remove_prefix(7);
      constexpr std::string_view sides[] = {"top", "right", "bottom", "left"};
      for (size_t i = 0; i < 4; ++i) {
        if (key == sides[i]) {
          frame.sides[i] = parseLine({}, words,references,dark);
          return;
        }
        if (key.starts_with(sides[i]) && key.substr(sides[i].size()).starts_with('-')) {
          auto property = key.substr(sides[i].size() + 1);
          if (property == "width" || property == "style" || property == "color") {
            mergeLine(frame.sides[i], parseLine(property, words,references,dark));
            return;
          }
        }
      }
      if (key != "width" && key != "style" && key != "color") {
        throw std::invalid_argument("Unknown border property");
      }
      for (size_t i = 0; i < 4; ++i) {
        auto index = i < words.size() ? i : i % 2;
        if (words.size() == 1) {
          index = 0;
        }
        mergeLine(frame.sides[i], parseLine(key, {&words[index], 1},references,dark));
      }
    }

  }

  namespace detail {
    CornerRadii normalizeCornerRadii(Size box, CornerRadii radii) {
      double factor=1;
      for(size_t i=0;i<4;i++) {
        const auto& a=radii[i];const auto& b=radii[(i+1)%4];
        const double sum=i%2?double(a.y)+b.y:double(a.x)+b.x;
        if(sum>0)factor=std::min(factor,std::max(0.f,i%2?box.height:box.width)/sum);
      }
      for(auto& r:radii) {r.x=float(r.x*factor);r.y=float(r.y*factor);}
      return radii;
    }

    CornerRadii resolveCornerRadii(const Frame& frame,Size box,float fallback) {
      CornerRadii result;
      auto resolve=[](std::optional<double> fraction,const RetainedLength& math,float dimension,float absolute) {
        if(math)return math.resolve(dimension).value_or(0.f);
        if(!fraction)return std::max(0.f,absolute);
        if(!std::isfinite(dimension)||dimension<0)return 0.f;
        return float(css::detail::normalizedMathResult(*fraction*dimension,geometryRange).value_or(0.0));
      };
      for(size_t i=0;i<4;i++) {
        const auto& axes=frame.radiusAxes[i];
        const auto length=frame.corners[i].value_or(fallback);
        result[i]={resolve(axes.horizontalPercent,axes.horizontalMath,box.width,length),
                   resolve(axes.verticalPercent,axes.verticalMath,box.height,axes.vertical.value_or(length))};
        if(result[i].x==0||result[i].y==0)result[i]={};
      }
      return normalizeCornerRadii(box,result);
    }

    void mergeFrame(Frame& dest, const Frame& src) {
      for (size_t i = 0; i < 4; ++i) {
        mergeLine(dest.sides[i], src.sides[i]);
        if (src.corners[i]) { dest.corners[i] = src.corners[i]; dest.radiusAxes[i]=src.radiusAxes[i]; }
      }
      mergeLine(dest.outline, src.outline);
      if (src.offset) dest.offset = src.offset;
    }

    namespace {
      constexpr float Insets::* edgeFields[] = {&Insets::left,&Insets::top,&Insets::right,&Insets::bottom};
      constexpr std::string_view edgeNames[] = {"left","top","right","bottom"};
      void mergeEdges(std::optional<Insets>& dest, std::array<bool,4>& destSet,PercentageEdges& destPercent,RetainedEdges& destMath,
                      const std::optional<Insets>& source, const std::array<bool,4>& sourceSet,
                      const PercentageEdges& sourcePercent,const RetainedEdges& sourceMath) {
        if (!source) return;
        if (!dest) dest = Insets{};
        for (size_t i=0;i<4;i++) if (sourceSet[i]) {
          (*dest).*edgeFields[i] = (*source).*edgeFields[i];
          destPercent[i]=sourcePercent[i];destMath[i]=sourceMath[i];
          destSet[i] = true;
        }
      }
      Insets resolvedEdges(const std::optional<Insets>& value, const std::array<bool,4>& mask,
          const PercentageEdges& percentages,const RetainedEdges& math,Insets base,SizeReference containingBlock) {
        // CSS physical and logical margins/padding use the containing
        // inline size (width in horizontal-tb), including top/bottom.
        if (value) for (size_t i=0;i<4;i++) if (mask[i])
          base.*edgeFields[i]=resolvePercentageSpacing((*value).*edgeFields[i],percentages[i],containingBlock.width,math[i]);
        return base;
      }
    }
    float resolvePercentageSpacing(float absolute,std::optional<double> fraction,std::optional<float> reference,const RetainedLength& math) {
      if(math)return math.resolve(reference).value_or(0.f);
      if(!fraction)return absolute;
      if(!reference||!std::isfinite(*reference)||*reference<0)return 0.f;
      const double value=double(*fraction)*double(*reference);
      return float(css::detail::normalizedMathResult(value,geometryRange).value_or(0.0));
    }
    float resolvePanelGap(float absolute,std::optional<double> fraction,SizeReference content,Orientation orientation,const RetainedLength& math) {
      return resolvePercentageSpacing(absolute,fraction,orientation==Orientation::Vertical?content.height:content.width,math);
    }
    Insets BasicCssStyle::resolvedPadding(Insets base,SizeReference reference) const {
      return resolvedEdges(padding,paddingSet,spacingPercentages.padding,spacingPercentages.paddingMath,base,reference);
    }
    Insets BasicCssStyle::resolvedMargin(Insets base,SizeReference reference) const {
      return resolvedEdges(margin,marginSet,spacingPercentages.margin,spacingPercentages.marginMath,base,reference);
    }
    float BasicCssStyle::resolvedGap(float fallback,SizeReference content,Orientation orientation) const {
      return resolvePanelGap(gap.value_or(fallback),spacingPercentages.gap,content,orientation,spacingPercentages.gapMath);
    }
    bool GeneratedText::relativeGeometry() const {
      return percentages.any() || std::ranges::any_of(paddingPercentages,
        [](auto value){return value.has_value();})||
        std::ranges::any_of(paddingMath,[](const auto& value){return bool(value);});
    }
    Constraints GeneratedText::resolvedLimits(SizeReference reference) const {
      if(!percentages.any())return limits;
      BasicCssStyle raw;
      raw.width=width;raw.height=height;raw.minWidth=minWidth;raw.maxWidth=maxWidth;
      raw.minHeight=minHeight;raw.maxHeight=maxHeight;raw.percentages=percentages;
      return raw.resolvedConstraints({},reference);
    }
    Insets GeneratedText::resolvedPadding(SizeReference reference) const {
      BasicCssStyle raw;
      raw.padding=padding;raw.paddingSet.fill(true);raw.spacingPercentages.padding=paddingPercentages;raw.spacingPercentages.paddingMath=paddingMath;
      return raw.resolvedPadding({},reference);
    }
    bool RetainedLength::operator==(const RetainedLength& other)const {
      return expression==other.expression||(expression&&other.expression&&*expression==*other.expression);
    }
    std::optional<float> RetainedLength::resolve(std::optional<float> reference)const {
      if(!expression||!reference)return {};
      const auto length=expression->resolve(*reference,geometryRange);
      if(!length)return {};
      return static_cast<float>(*length);
    }
    Constraints BasicCssStyle::resolvedConstraints(Constraints base, SizeReference containingBlock) const {
      auto resolve=[](std::optional<float> absolute,std::optional<double> percent,const RetainedLength& math,
                      std::optional<float> reference,std::optional<float> indefinite) -> std::optional<float> {
        if(math) {
          const auto value=math.resolve(reference);
          return value?value:indefinite;
        }
        if(!percent)return absolute;
        if(!reference||!std::isfinite(*reference)||*reference<0)return indefinite;
        const double value=double(*percent)*double(*reference);
        const auto bounded=css::detail::normalizedMathResult(value,geometryRange);
        return bounded?std::optional(float(*bounded)):indefinite;
      };
      const auto preferredWidth=resolve(width,percentages.width,percentages.widthMath,containingBlock.width,{});
      const auto preferredHeight=resolve(height,percentages.height,percentages.heightMath,containingBlock.height,{});
      const auto lowWidth=resolve(minWidth,percentages.minWidth,percentages.minWidthMath,containingBlock.width,0.f);
      const auto highWidth=resolve(maxWidth,percentages.maxWidth,percentages.maxWidthMath,containingBlock.width,unbounded);
      const auto lowHeight=resolve(minHeight,percentages.minHeight,percentages.minHeightMath,containingBlock.height,0.f);
      const auto highHeight=resolve(maxHeight,percentages.maxHeight,percentages.maxHeightMath,containingBlock.height,unbounded);
      auto axis = [](float& min, float& max, std::optional<float> lo, std::optional<float> hi, std::optional<float> size) {
        min = lo.value_or(min);
        max = std::max(min,hi.value_or(max));
        if (size) min = max = std::clamp(*size,min,max);
      };
      // A declared width/height historically overrides imperative size limits;
      // explicit CSS min/max constrain it.
      if (preferredWidth) { base.min.width=0; base.max.width=unbounded; }
      if (preferredHeight) { base.min.height=0; base.max.height=unbounded; }
      axis(base.min.width,base.max.width,lowWidth,highWidth,preferredWidth);
      if (!preferredHeight && !lowHeight && themeMinimumHeight)
        base.min.height=std::min(highHeight.value_or(base.max.height),std::max(base.min.height,*themeMinimumHeight));
      axis(base.min.height,base.max.height,lowHeight,highHeight,preferredHeight);
      return base;
    }

    bool cssWideValue(std::string_view v) {
      std::string word(v);
      for (auto& c:word) if (c>='A' && c<='Z') c+='a'-'A';
      return word=="inherit" || word=="initial" || word=="unset" || word=="revert";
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
      const auto words=components(v);
      if(words.empty()||words.size()>2)throw std::invalid_argument("Expected one or two logical edge values");
      return {make(prefix+a+std::string(rest),words.front()),make(prefix+b+std::string(rest),words.back())};
    }

    ColorScheme parseColorScheme(std::string_view source) {
      auto tokens=css::lex(source);
      if(!tokens)throw std::invalid_argument("Invalid color-scheme");
      using K=css::TokenKind;
      ColorScheme result;
      bool normal=false,hasScheme=false;
      for(const auto& token:*tokens) {
        if(token.kind==K::Comment||token.kind==K::Whitespace||token.kind==K::End)continue;
        if(token.kind!=K::Identifier)throw std::invalid_argument("Expected color-scheme keywords");
        auto decoded=css::identifierName(token.text);
        if(!decoded)throw std::invalid_argument("Expected color-scheme identifier");
        for(auto& c:*decoded)if(c>='A'&&c<='Z')c+='a'-'A';
        if(*decoded=="normal") {
          if(normal||hasScheme||result.only)throw std::invalid_argument("color-scheme normal must stand alone");
          normal=true;continue;
        }
        if(normal)throw std::invalid_argument("color-scheme normal must stand alone");
        if(*decoded=="only") {
          if(result.only)throw std::invalid_argument("Repeated color-scheme only");
          result.only=true;continue;
        }
        if(*decoded=="inherit"||*decoded=="initial"||*decoded=="unset"||*decoded=="revert"||
           *decoded=="revert-layer"||*decoded=="default")
          throw std::invalid_argument("Invalid color-scheme custom identifier");
        hasScheme=true;
        if(*decoded=="light")result.light=true;
        else if(*decoded=="dark") {
          if(!result.light&&!result.dark)result.firstDark=true;
          result.dark=true;
        }
      }
      if(!normal&&!hasScheme)throw std::invalid_argument("Expected color-scheme alternative");
      return result;
    }

    bool RetainedColor::operator==(const RetainedColor& other) const {
      return expression==other.expression||(expression&&other.expression&&*expression==*other.expression);
    }

    void BasicCssStyle::resolveSystemColors(const SystemColorResolver& resolver) {
      const css::detail::ColorLookup lookup{{},[&](SystemColor role) {
        return computedSrgb(resolver?resolver(role):std::nullopt);
      }};
      auto resolve=[&](auto& literal,auto& value,auto& role,auto& computedRole,RetainedColor& retained) {
        if(role) {
          value=css::detail::resolveColorOperand(css::detail::ColorOperand{*role},lookup);
          literal=value?std::optional(paintColor(*value)):std::nullopt;
          computedRole=value?role:std::nullopt;
          role.reset();
        }
        if(!retained)return;
        auto tree=*retained.expression;
        if(css::detail::freezeSystemOperands(tree,lookup))
          retained.expression=std::make_shared<const css::detail::ColorExpression>(std::move(tree));
        // A system-only expression computes at its origin, not after
        // inheritance. Keep only expressions still needing currentColor.
        if(auto resolved=css::detail::evaluateColorExpression(*retained.expression,{})) {
          value=std::move(resolved);literal=paintColor(*value);retained={};
        }
      };
      resolve(foreground,foregroundValue,foregroundSystem,foregroundComputedSystem,foregroundExpression);
      resolve(background,backgroundValue,backgroundSystem,backgroundComputedSystem,backgroundExpression);
      resolve(placeholder,placeholderValue,placeholderSystem,placeholderComputedSystem,placeholderExpression);
      for(auto& side:frame.sides)resolve(side.color,side.colorValue,side.systemColor,side.computedSystem,side.colorExpression);
      resolve(frame.outline.color,frame.outline.colorValue,frame.outline.systemColor,frame.outline.computedSystem,frame.outline.colorExpression);
    }

    void BasicCssStyle::resolveForegroundExpression(const std::optional<ComputedColor>& inherited) {
      if(!foregroundExpression)return;
      foregroundValue=css::detail::evaluateColorExpression(*foregroundExpression.expression,{inherited,{}});
      foreground=foregroundValue?std::optional(paintColor(*foregroundValue)):std::nullopt;
      if(foregroundValue)foregroundExpression={}; // color itself inherits a concrete computed value
    }

    bool BasicCssStyle::needsContextColors() const {
      return backgroundCurrentColor||placeholderFromText||backgroundExpression||placeholderExpression||
        frame.outline.currentColor||frame.outline.colorExpression||
        std::ranges::any_of(frame.sides,[](const Line& line){return line.currentColor||bool(line.colorExpression);});
    }

    void BasicCssStyle::resolveContextColors(const std::optional<ComputedColor>& foreground) {
      if(backgroundCurrentColor)backgroundValue=foreground;
      if(placeholderFromText)placeholderValue=foreground;
      const css::detail::ColorLookup lookup{foreground,{}};
      auto resolve=[&](auto& literal,auto& value,const RetainedColor& expression) {
        if(!expression)return;
        value=css::detail::evaluateColorExpression(*expression.expression,lookup);
        literal=value?std::optional(paintColor(*value)):std::nullopt;
      };
      resolve(background,backgroundValue,backgroundExpression);
      resolve(placeholder,placeholderValue,placeholderExpression);
      auto line=[&](Line& side){
        if(side.currentColor)side.colorValue=foreground;
        resolve(side.color,side.colorValue,side.colorExpression);
      };
      for(auto& side:frame.sides)line(side);
      line(frame.outline);
    }

    void BasicCssStyle::inheritText(const BasicCssStyle& src) {
      if (src.foreground||src.foregroundCurrentColor||src.foregroundSystem||src.foregroundExpression) {foreground=src.foreground;foregroundValue=src.foregroundValue;foregroundExpression=src.foregroundExpression;foregroundCurrentColor=src.foregroundCurrentColor;foregroundSystem=src.foregroundSystem;foregroundComputedSystem=src.foregroundComputedSystem;foregroundInherits=src.foregroundInherits;}
      if (src.family) family = src.family;
      if (src.fontSize) fontSize = src.fontSize;
      if(src.lineHeight)lineHeight=src.lineHeight;
      if (src.bold) bold = src.bold;
      if (src.italic) italic = src.italic;
      if (src.direction) direction = src.direction;
      if (src.colorScheme) colorScheme=src.colorScheme;
      if (src.forcedColorAdjust) forcedColorAdjust=src.forcedColorAdjust;
      if (src.listStyleType) listStyleType = src.listStyleType;
    }

    void BasicCssStyle::merge(const BasicCssStyle& src) {
      inheritText(src);
      if (src.background||src.backgroundCurrentColor||src.backgroundSystem||src.backgroundExpression) {background=src.background;backgroundValue=src.backgroundValue;backgroundExpression=src.backgroundExpression;backgroundCurrentColor=src.backgroundCurrentColor;backgroundSystem=src.backgroundSystem;backgroundComputedSystem=src.backgroundComputedSystem;}
      if (src.underline) underline = src.underline;
      if (src.strike) strike = src.strike;
      if (src.placeholder||src.placeholderSystem||src.placeholderFromText||src.placeholderExpression) {placeholder=src.placeholder;placeholderValue=src.placeholderValue;placeholderExpression=src.placeholderExpression;placeholderSystem=src.placeholderSystem;placeholderComputedSystem=src.placeholderComputedSystem;placeholderFromText=src.placeholderFromText;}
      if (src.widthSet || src.width || src.percentages.width || src.percentages.widthMath) { width=src.width; percentages.width=src.percentages.width; percentages.widthMath=src.percentages.widthMath; widthSet=true; }
      if (src.heightSet || src.height || src.percentages.height || src.percentages.heightMath) { height=src.height; percentages.height=src.percentages.height; percentages.heightMath=src.percentages.heightMath; heightSet=true; }
      if (src.gap||src.spacingPercentages.relativeGap()) {gap=src.gap;spacingPercentages.gap=src.spacingPercentages.gap;spacingPercentages.gapMath=src.spacingPercentages.gapMath;}
      if (src.alignSelfSet || src.alignSelf) { alignSelf=src.alignSelf; alignSelfSet=true; }
      if (src.minWidth || src.percentages.minWidth || src.percentages.minWidthMath) { minWidth=src.minWidth; percentages.minWidth=src.percentages.minWidth; percentages.minWidthMath=src.percentages.minWidthMath; }
      if (src.maxWidth || src.percentages.maxWidth || src.percentages.maxWidthMath) { maxWidth=src.maxWidth; percentages.maxWidth=src.percentages.maxWidth; percentages.maxWidthMath=src.percentages.maxWidthMath; }
      if (src.minHeight || src.percentages.minHeight || src.percentages.minHeightMath) { minHeight=src.minHeight; percentages.minHeight=src.percentages.minHeight; percentages.minHeightMath=src.percentages.minHeightMath; }
      if (src.maxHeight || src.percentages.maxHeight || src.percentages.maxHeightMath) { maxHeight=src.maxHeight; percentages.maxHeight=src.percentages.maxHeight; percentages.maxHeightMath=src.percentages.maxHeightMath; }
      mergeEdges(padding,paddingSet,spacingPercentages.padding,spacingPercentages.paddingMath,src.padding,src.paddingSet,src.spacingPercentages.padding,src.spacingPercentages.paddingMath);
      mergeEdges(margin,marginSet,spacingPercentages.margin,spacingPercentages.marginMath,src.margin,src.marginSet,src.spacingPercentages.margin,src.spacingPercentages.marginMath);
      mergeFrame(frame, src.frame);
    }

    bool hasContextualColor(std::string_view value) {return css::detail::hasLightDark(value);}

    bool hasContextualLength(std::string_view value) {
      auto tokens=css::lex(value);
      if(!tokens)return false;
      for(const auto& token:*tokens) {
        if(token.kind!=css::TokenKind::Dimension&&token.kind!=css::TokenKind::Percentage)continue;
        if(auto parsed=css::detail::parseLength(token.text);parsed&&parsed->unit!=css::detail::LengthUnit::Px)return true;
      }
      return false;
    }

    bool applyBasicDeclaration(BasicCssStyle& style, const css::Node& declaration,
        const FontLengthReferences& fonts) {
      const auto& viewport=fonts.viewport;
      css::detail::LengthContext references{fonts.element,fonts.root,{},viewport.large.width,viewport.large.height,
        viewport.small.width,viewport.small.height,viewport.dynamic.width,viewport.dynamic.height};
      const auto& key = declaration.name;
      const auto& original = declaration.value;
      // Do not load fonts for ordinary pixel/percentage/viewport values.
      if(auto tokens=css::lex(original)) {
        bool local=false,root=false,localLine=false,rootLine=false;
        for(const auto& token:*tokens)if(token.kind==css::TokenKind::Dimension)
          if(auto length=css::detail::parseLength(token.text);length) {
            if(css::detail::isFontMetric(length->unit)) {
              if(css::detail::isRootFontMetric(length->unit))root=true;else local=true;
            } else if(length->unit==css::detail::LengthUnit::Lh)localLine=true;
            else if(length->unit==css::detail::LengthUnit::Rlh)rootLine=true;
          }
        if(local) {
          const auto& provider=key=="font-size"?fonts.parentMetrics:fonts.elementMetrics;
          if(provider) {const auto m=provider();references.fontMetrics={m.ex,m.cap,m.ch,m.ic};}
        }
        if(root&&fonts.rootMetrics) {const auto m=fonts.rootMetrics();references.rootFontMetrics={m.ex,m.cap,m.ch,m.ic};}
        if(localLine) {
          const auto& provider=(key=="font-size"||key=="line-height")?fonts.parentLine:fonts.elementLine;
          if(provider)references.lineHeight=provider();
        }
        if(rootLine&&fonts.rootLine)references.rootLineHeight=fonts.rootLine();
      }
      if(hasContextualColor(original)) {
        const bool colorProperty=key=="color"||key=="background"||key=="background-color"||
          key=="placeholder-color"||key.starts_with("border")||key.starts_with("outline");
        if(!colorProperty)throw std::invalid_argument("light-dark() requires a color-valued declaration");
      }
      const auto& value=original;
      if (key=="all") {
        if(!cssWideValue(value))throw std::invalid_argument("Expected CSS-wide value for all");
        return true;
      }
      if (logicalDeclaration(key)) {
        if (cssWideValue(value)) return true;
        for (const auto& d : physicalDeclarations(declaration,style.direction.value_or(Direction::LeftToRight),value))
          if (!applyBasicDeclaration(style,d,fonts)) throw std::invalid_argument("Unsupported logical declaration");
      } else if (key == "color-scheme") {
        style.colorScheme=parseColorScheme(value);
      } else if (key == "forced-color-adjust") {
        const auto word=css::detail::colorKeyword(value);
        if(word=="auto")style.forcedColorAdjust=ForcedColorAdjust::Auto;
        else if(word=="none")style.forcedColorAdjust=ForcedColorAdjust::None;
        else if(word=="preserve-parent-color")style.forcedColorAdjust=ForcedColorAdjust::PreserveParentColor;
        else throw std::invalid_argument("Expected forced-color-adjust: auto, none or preserve-parent-color");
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
      else if (key == "color") {
        declaredColor(style.foreground,style.foregroundValue,style.foregroundCurrentColor,
          style.foregroundSystem,style.foregroundExpression,value,references,fonts.darkScheme);
        style.foregroundComputedSystem.reset();style.foregroundInherits=style.foregroundCurrentColor;
      }
      else if (key == "placeholder-color") {
        declaredColor(style.placeholder,style.placeholderValue,style.placeholderFromText,
          style.placeholderSystem,style.placeholderExpression,value,references,fonts.darkScheme);
        style.placeholderComputedSystem.reset();
      }
      else if (key == "background-color" || key == "background") {
        declaredColor(style.background,style.backgroundValue,style.backgroundCurrentColor,
          style.backgroundSystem,style.backgroundExpression,value,references,fonts.darkScheme);
        style.backgroundComputedSystem.reset();
      }
      else if (key.starts_with("border") || key.starts_with("outline")) frameDeclaration(style.frame, key, value,references,fonts.darkScheme);
      else if (key == "gap") {auto parsed=spacingLength(value,references,true);style.gap=parsed.absolute;style.spacingPercentages.gap=parsed.percentage;style.spacingPercentages.gapMath=parsed.math;}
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
      else if (key == "padding") {auto parsed=edges(value,references);style.padding=parsed.absolute;style.spacingPercentages.padding=parsed.percentages;style.spacingPercentages.paddingMath=parsed.math;style.paddingSet.fill(true);}
      else if (key == "margin") {auto parsed=edges(value,references);style.margin=parsed.absolute;style.spacingPercentages.margin=parsed.percentages;style.spacingPercentages.marginMath=parsed.math;style.marginSet.fill(true);}
      else if (key.starts_with("padding-") || key.starts_with("margin-")) {
        const bool pad=key.starts_with("padding-");
        auto side=key.substr(pad?8:7);
        auto it=std::ranges::find(edgeNames,side);
        if (it==std::end(edgeNames)) return false;
        size_t i=static_cast<size_t>(it-std::begin(edgeNames));
        auto& target=pad?style.padding:style.margin;
        auto& mask=pad?style.paddingSet:style.marginSet;
        if (!target) target=Insets{};
        const auto parsed=spacingLength(value,references,true);
        (*target).*edgeFields[i]=parsed.absolute;
        (pad?style.spacingPercentages.padding:style.spacingPercentages.margin)[i]=parsed.percentage;
        (pad?style.spacingPercentages.paddingMath:style.spacingPercentages.marginMath)[i]=parsed.math;
        mask[i]=true;
      }
      else if (key=="width"||key=="height"||key=="min-width"||key=="min-height"||key=="max-width"||key=="max-height") {
        struct Slot {
          std::string_view property;
          std::optional<float> BasicCssStyle::* absolute;
          std::optional<double> PercentageDimensions::* percent;
          RetainedLength PercentageDimensions::* math;
        };
        constexpr Slot slots[]={
          {"width",&BasicCssStyle::width,&PercentageDimensions::width,&PercentageDimensions::widthMath},
          {"height",&BasicCssStyle::height,&PercentageDimensions::height,&PercentageDimensions::heightMath},
          {"min-width",&BasicCssStyle::minWidth,&PercentageDimensions::minWidth,&PercentageDimensions::minWidthMath},
          {"min-height",&BasicCssStyle::minHeight,&PercentageDimensions::minHeight,&PercentageDimensions::minHeightMath},
          {"max-width",&BasicCssStyle::maxWidth,&PercentageDimensions::maxWidth,&PercentageDimensions::maxWidthMath},
          {"max-height",&BasicCssStyle::maxHeight,&PercentageDimensions::maxHeight,&PercentageDimensions::maxHeightMath}};
        const auto& slot=*std::ranges::find(slots,key,&Slot::property);
        std::optional<float> absolute;std::optional<double> percent;RetainedLength math;
        if (value=="auto"&&(key=="width"||key=="height")) {}
        else if (value=="auto"&&key.starts_with("min-")) absolute=0.f;
        else if (value=="none"&&key.starts_with("max-")) absolute=unbounded;
        else if(auto parsed=css::detail::evaluateMath(value,references,true,geometryRange);
                parsed&&parsed->kind==css::detail::MathKind::Length&&!parsed->expression.instructions.empty()) {
          math.expression=std::make_shared<const css::detail::LengthExpression>(std::move(parsed->expression));
        } else {
          const auto computed=spacingLength(value,references);
          if(computed.percentage)percent=computed.percentage;
          else absolute=computed.absolute;
        }
        style.*slot.absolute=absolute;style.percentages.*slot.percent=percent;style.percentages.*slot.math=std::move(math);
        if(key=="width")style.widthSet=true;
        if(key=="height")style.heightSet=true;
      }
      else if (key == "font-size") {
        references.em=fonts.parent;references.percentage=fonts.parent;
        style.fontSize = length(value,references,fontRange);
      } else if (key=="line-height") {
        using Kind=text::LineHeight::Kind;
        auto keyword=value;for(auto& c:keyword)if(c>='A'&&c<='Z')c+='a'-'A';
        if(keyword=="normal")style.lineHeight=text::LineHeight{};
        else {
          // A number is not a length: keep its multiplier through inheritance.
          auto tokens=css::lex(value);
          const css::Token* only=nullptr;
          if(tokens)for(const auto& token:*tokens) {
            if(token.kind==css::TokenKind::Whitespace||token.kind==css::TokenKind::Comment||token.kind==css::TokenKind::End)continue;
            if(only){only=nullptr;break;}only=&token;
          }
          if(only&&only->kind==css::TokenKind::Number) {
            auto word=only->text;if(word.starts_with('+'))word.remove_prefix(1);
            double number{};
            if(!css::detail::number(word,number)||number<0)
              throw std::invalid_argument("Invalid line-height factor");
            style.lineHeight=text::LineHeight{Kind::Factor,float(std::min(number,lineFactorRange.maximum))};
          } else {
            references.percentage=fonts.element;
            auto math=css::detail::evaluateMath(value,references,false,lineFactorRange);
            if(math&&math->kind==css::detail::MathKind::Number) {
              style.lineHeight=text::LineHeight{Kind::Factor,float(math->value)};
            // Re-evaluate the original length/percentage with its own
            // range; the number's multiplier ceiling is not a pixel limit.
            } else style.lineHeight=text::LineHeight{Kind::Length,length(value,references,geometryRange)};
          }
        }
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
      constexpr std::string_view properties[] = {"all", "color-scheme", "forced-color-adjust", "direction", "align-self", "font-family", "color", "placeholder-color", "list-style-type", "list-style",
        "background-color", "background", "gap", "padding", "margin", "width", "height",
        "font-size", "line-height", "font-weight", "font-style", "text-decoration", "text-decoration-line", "outline", "outline-width", "outline-color",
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

    bool supportsBasicValue(std::string_view property,std::string_view value) {
      if(property.starts_with("--")&&property.size()>2)return css::validSubstitutionSyntax(value);
      // This is the portable/basic renderer capability, not the SDL
      // validator. Apple accepts the grammar but has no active host
      // palette and not all native paint channels are exposed.
      if(property=="forced-color-adjust")return false;
      if(!supportsBasicDeclaration(property)||value.empty())return false;
      if(css::hasSubstitution(value))return css::validSubstitutionSyntax(value);
      if(cssWideValue(value)||layerRollbackKeyword(value))return true;
      // The portable font bridge accepts one family name, not a CSS
      // fallback list. Its ordinary declaration stores the text directly,
      // so check the single-name syntax rather than accepting arbitrary text.
      if(property=="font-family") {
        auto tokens=css::lex(value);if(!tokens)return false;
        bool word=false,quoted=false;
        for(const auto& token:*tokens) {
          using K=css::TokenKind;
          if(token.kind==K::Whitespace||token.kind==K::End)continue;
          if(token.kind==K::String&&!word&&!quoted) {
            auto name=css::stringValue(token.text);if(!name||name->empty())return false;
            quoted=true;continue;
          }
          if(token.kind!=K::Identifier||quoted)return false;
          auto name=css::identifierName(token.text);if(!name||cssWideValue(*name)||layerRollbackKeyword(*name))return false;
          word=true;
        }
        if(!word&&!quoted)return false;
      }
      try {
        BasicCssStyle probe;
        css::Node decl{css::NodeKind::Declaration,{},std::string(property),std::string(value)};
        return applyBasicDeclaration(probe,decl,validationFontLengths);
      } catch(const std::invalid_argument&) {
        return false;
      }
    }

    css::SupportsEnvironment basicSupportsEnvironment() {
      return {supportsBasicValue,supportsSelector};
    }

    void resetBasicDeclaration(BasicCssStyle& dest, const BasicCssStyle& base, std::string_view key) {
      if (key == "color-scheme") dest.colorScheme=base.colorScheme;
      else if (key == "forced-color-adjust") dest.forcedColorAdjust=base.forcedColorAdjust;
      else if (key == "direction") dest.direction = base.direction;
      else if (key == "font-family") dest.family = base.family;
      else if (key == "list-style-type" || key == "list-style") dest.listStyleType = base.listStyleType;
      else if (key == "color") {dest.foreground=base.foreground;dest.foregroundValue=base.foregroundValue;dest.foregroundExpression=base.foregroundExpression;dest.foregroundCurrentColor=base.foregroundCurrentColor;dest.foregroundSystem=base.foregroundSystem;dest.foregroundComputedSystem=base.foregroundComputedSystem;dest.foregroundInherits=base.foregroundInherits;}
      else if (key == "placeholder-color") {dest.placeholder=base.placeholder;dest.placeholderValue=base.placeholderValue;dest.placeholderExpression=base.placeholderExpression;dest.placeholderSystem=base.placeholderSystem;dest.placeholderComputedSystem=base.placeholderComputedSystem;dest.placeholderFromText=base.placeholderFromText;}
      else if (key == "background" || key == "background-color") {dest.background=base.background;dest.backgroundValue=base.backgroundValue;dest.backgroundExpression=base.backgroundExpression;dest.backgroundCurrentColor=base.backgroundCurrentColor;dest.backgroundSystem=base.backgroundSystem;dest.backgroundComputedSystem=base.backgroundComputedSystem;}
      else if (key == "gap") {dest.gap=base.gap;dest.spacingPercentages.gap=base.spacingPercentages.gap;dest.spacingPercentages.gapMath=base.spacingPercentages.gapMath;}
      else if (key == "align-self") {dest.alignSelf=base.alignSelf;dest.alignSelfSet=true;}
      else if (key == "padding") {dest.padding=base.padding;dest.paddingSet=base.paddingSet;dest.spacingPercentages.padding=base.spacingPercentages.padding;dest.spacingPercentages.paddingMath=base.spacingPercentages.paddingMath;}
      else if (key == "margin") {dest.margin=base.margin;dest.marginSet=base.marginSet;dest.spacingPercentages.margin=base.spacingPercentages.margin;dest.spacingPercentages.marginMath=base.spacingPercentages.marginMath;}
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
        (pad?dest.spacingPercentages.padding:dest.spacingPercentages.margin)[i]=
          (pad?base.spacingPercentages.padding:base.spacingPercentages.margin)[i];
        (pad?dest.spacingPercentages.paddingMath:dest.spacingPercentages.marginMath)[i]=
          (pad?base.spacingPercentages.paddingMath:base.spacingPercentages.marginMath)[i];
        mask[i]=true;
      }
      else if (key == "width") { dest.width=base.width; dest.percentages.width=base.percentages.width;dest.percentages.widthMath=base.percentages.widthMath; dest.widthSet=true; }
      else if (key == "height") { dest.height=base.height; dest.percentages.height=base.percentages.height;dest.percentages.heightMath=base.percentages.heightMath; dest.heightSet=true; }
      else if (key == "min-width") {dest.minWidth=base.minWidth;dest.percentages.minWidth=base.percentages.minWidth;dest.percentages.minWidthMath=base.percentages.minWidthMath;}
      else if (key == "min-height") {dest.minHeight=base.minHeight;dest.percentages.minHeight=base.percentages.minHeight;dest.percentages.minHeightMath=base.percentages.minHeightMath;}
      else if (key == "max-width") {dest.maxWidth=base.maxWidth;dest.percentages.maxWidth=base.percentages.maxWidth;dest.percentages.maxWidthMath=base.percentages.maxWidthMath;}
      else if (key == "max-height") {dest.maxHeight=base.maxHeight;dest.percentages.maxHeight=base.percentages.maxHeight;dest.percentages.maxHeightMath=base.percentages.maxHeightMath;}
      else if (key == "font-size") dest.fontSize = base.fontSize;
      else if(key=="line-height")dest.lineHeight=base.lineHeight;
      else if (key == "font-weight") dest.bold = base.bold;
      else if (key == "font-style") dest.italic = base.italic;
      else if (key == "text-decoration" || key == "text-decoration-line") { dest.underline = base.underline; dest.strike = base.strike; }
      else {
        auto resetLine = [](Line& line, const Line& from, std::string_view suffix) {
          if (suffix.empty()) line = from;
          else if (suffix == "-width") line.width = from.width;
          else if (suffix == "-style") line.style = from.style;
          else if (suffix == "-color") { line.color = from.color; line.colorValue=from.colorValue; line.colorExpression=from.colorExpression; line.currentColor = from.currentColor; line.systemColor=from.systemColor;line.computedSystem=from.computedSystem; }
        };
        if (key == "outline-offset") dest.frame.offset = base.frame.offset;
        else if (key.starts_with("outline")) resetLine(dest.frame.outline,base.frame.outline,key.substr(7));
        else if (key == "border-radius") {dest.frame.corners = base.frame.corners;dest.frame.radiusAxes=base.frame.radiusAxes;}
        else if (key.starts_with("border")) {
          constexpr std::string_view corners[] = {"border-top-left-radius", "border-top-right-radius",
            "border-bottom-right-radius", "border-bottom-left-radius"};
          constexpr std::string_view sides[] = {"border-top", "border-right", "border-bottom", "border-left"};
          for (size_t i=0; i<4; ++i) {
            if (key == corners[i]) { dest.frame.corners[i] = base.frame.corners[i]; dest.frame.radiusAxes[i]=base.frame.radiusAxes[i]; return; }
            if (key.starts_with(sides[i])) { resetLine(dest.frame.sides[i],base.frame.sides[i],key.substr(sides[i].size())); return; }
          }
          for (size_t i=0; i<4; ++i) resetLine(dest.frame.sides[i],base.frame.sides[i],key.substr(6));
        }
      }
    }

    void applyComputedBasicDeclaration(BasicCssStyle& style, const BasicCssStyle& inheritedText,
        const BasicCssStyle& parent, const css::Node& declaration, std::optional<std::string> value,
        const BasicCssStyle* authorBase, const FontLengthReferences& fonts) {
      if(declaration.name=="all") {
        // CSS all resets only the supported standard longhands. Direction,
        // custom properties and nonstandard native properties are excluded.
        // Expand at computed-value time in cascade order, after var().
        if(value&&!cssWideValue(*value))value.reset();
        constexpr std::string_view properties[]={"color-scheme","forced-color-adjust","font-family",
          "list-style-type","color","background-color","gap","align-self",
          "padding","margin","width","height","min-width","min-height",
          "max-width","max-height","font-size","line-height","font-weight","font-style",
          "text-decoration-line","outline","outline-offset","border","border-radius"};
        for(auto property:properties) {
          auto longhand=declaration;longhand.name=property;
          applyComputedBasicDeclaration(style,inheritedText,parent,longhand,value,authorBase,fonts);
        }
        return;
      }
      BasicCssStyle initial;
      initial.background = Color{0,0,0,0};
      initial.backgroundValue=computedSrgb(initial.background);
      initial.padding = Insets{};
      initial.margin = Insets{};
      initial.paddingSet.fill(true);
      initial.marginSet.fill(true);
      initial.minWidth=initial.minHeight=0.f;
      initial.maxWidth=initial.maxHeight=unbounded;
      initial.gap = 0;
      initial.lineHeight=text::LineHeight{};
      initial.bold = false;
      initial.italic = false;
      initial.underline = initial.strike = false;
      initial.direction = Direction::LeftToRight;
      initial.colorScheme=ColorScheme{};
      initial.forcedColorAdjust=ForcedColorAdjust::Auto;
      initial.listStyleType = ListStyle::Disc;
      Line line{3.f,BorderStyle::None,{},true};
      initial.frame.sides.fill(line);
      initial.frame.corners.fill(0.f);
      initial.frame.outline = line;
      initial.frame.offset = 0;
      auto unset = initial;
      // Text inherited from an unstyled parent uses native defaults.
      unset.foreground = inheritedText.foreground;
      unset.foregroundValue=inheritedText.foregroundValue;
      unset.foregroundExpression=inheritedText.foregroundExpression;
      unset.foregroundCurrentColor=inheritedText.foregroundCurrentColor;
      unset.foregroundSystem=inheritedText.foregroundSystem;
      unset.foregroundComputedSystem=inheritedText.foregroundComputedSystem;
      unset.foregroundInherits=true;
      unset.family = inheritedText.family;
      unset.fontSize = inheritedText.fontSize;
      unset.lineHeight=inheritedText.lineHeight;
      unset.bold = inheritedText.bold;
      unset.italic = inheritedText.italic;
      unset.direction = parent.direction;
      unset.colorScheme=parent.colorScheme;
      unset.forcedColorAdjust=parent.forcedColorAdjust;
      unset.listStyleType = inheritedText.listStyleType;
      if (value) {
        std::string word = *value;
        for (auto& c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (word == "initial") { resetBasicDeclaration(style, initial, declaration.name); return; }
        if (word == "inherit") { resetBasicDeclaration(style, parent, declaration.name); if(declaration.name=="color")style.foregroundInherits=true;return; }
        if (word == "unset") { resetBasicDeclaration(style, unset, declaration.name); return; }
        if (word == "revert") {
          // Roll back the author origin to the
          // inherited/theme baseline, not to an earlier author declaration.
          const BasicCssStyle empty;
          const auto& base = authorBase ? *authorBase : empty;
          const auto& key = declaration.name;
          resetBasicDeclaration(style,base,key);
          // A missing author override is different from an explicit zero.
          if (key == "width") style.widthSet=base.widthSet;
          else if (key == "height") style.heightSet=base.heightSet;
          else if (key == "align-self") style.alignSelfSet=base.alignSelfSet;
          else if (key.starts_with("padding-") || key.starts_with("margin-")) {
            bool pad=key.starts_with("padding-");
            auto side=std::string_view(key).substr(pad?8:7);
            auto it=std::ranges::find(edgeNames,side);
            if(it!=std::end(edgeNames)) {
              auto i=static_cast<size_t>(it-std::begin(edgeNames));
              auto& mask=pad?style.paddingSet:style.marginSet;
              auto& edges=pad?style.padding:style.margin;
              mask[i]=(pad?base.paddingSet:base.marginSet)[i];
              if(std::ranges::none_of(mask,[](bool set){return set;}))edges.reset();
            }
          }
          return;
        }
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
          if (applyBasicDeclaration(next, computed,fonts)) { style = std::move(next); return; }
        } catch (const std::invalid_argument&) { }
      }
      // A winning invalid var() declaration computes to unset, not to a
      // lower-specificity declaration. Preserve unrelated longhands.
      resetBasicDeclaration(style, unset, declaration.name);
    }

    void applyLogicalDeclaration(BasicCssStyle& style, const BasicCssStyle& inherited,
        const BasicCssStyle& parent, const css::Node& node, std::optional<std::string> value,
        Direction direction, const BasicCssStyle* authorBase, const FontLengthReferences& fonts) {
      // Validate the entire shorthand after var() substitution, so a malformed
      // second edge does not leave the first edge partially applied.
      std::vector<css::Node> mapped;
      try {
        mapped=physicalDeclarations(node,direction,value);
        if (value && !cssWideValue(*value)) {
          BasicCssStyle probe;
          for (auto& d : mapped) if (!applyBasicDeclaration(probe,d,fonts))
            throw std::invalid_argument("Unsupported logical declaration");
        }
      } catch (const std::invalid_argument&) {
        value.reset();
        mapped=physicalDeclarations(node,direction,{});
      }
      for (auto& d : mapped)
        applyComputedBasicDeclaration(style,inherited,parent,d,value?std::optional(d.value):std::nullopt,authorBase,fonts);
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

    namespace {
    std::int32_t formulaInteger(std::string_view text) {
      if(text.starts_with('+')) {
        text.remove_prefix(1);
        if(text.starts_with('-')||text.starts_with('+'))throw std::invalid_argument("Invalid CSS An+B sign");
      }
      // Do not accept a second sign, fractions, exponent notation, or overflow.
      std::int32_t value{};
      auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),value);
      if(text.empty()||error!=std::errc{}||end!=text.data()+text.size())
        throw std::invalid_argument("Invalid CSS An+B integer");
      return value;
    }
    NthPattern parseFormula(std::string_view input) {
      // CSS Syntax's An+B microsyntax is token-sensitive: 2/**/n is
      // not a dimension, but +/**/n and n-/**/1 are legal.
      auto lexed=css::lex(input);
      if(!lexed)throw std::invalid_argument("Invalid CSS An+B tokens");
      const auto& tokens=*lexed;
      using K=css::TokenKind;
      size_t i=0;
      auto skip=[&]{while(tokens[i].kind==K::Comment||tokens[i].kind==K::Whitespace)++i;};
      auto fail=[]()->void {throw std::invalid_argument("Invalid CSS An+B formula");};
      auto digits=[](std::string_view text) {
        return !text.empty()&&std::ranges::all_of(text,[](char c){return c>='0'&&c<='9';});
      };
      auto decode=[&](std::string_view raw) {
        auto result=css::identifierName(raw);
        if(!result)fail();
        for(auto& c:*result)if(c>='A'&&c<='Z')c+='a'-'A';
        return *result;
      };
      skip();
      if(tokens[i].kind==K::Number) {
        auto b=formulaInteger(tokens[i++].text);skip();
        if(tokens[i].kind!=K::End)fail();
        return {0,b};
      }
      bool plus=false;
      if(tokens[i].kind==K::Delimiter&&tokens[i].text=="+") {
        plus=true;++i;
        while(tokens[i].kind==K::Comment)++i; // whitespace is not allowed here
      }
      std::int32_t a=1;
      std::string unit;
      if(tokens[i].kind==K::Dimension&&!plus) {
        auto raw=tokens[i++].text;
        size_t end=raw.starts_with('+')||raw.starts_with('-')?1:0;
        while(end<raw.size()&&raw[end]>='0'&&raw[end]<='9')++end;
        a=formulaInteger(raw.substr(0,end));
        unit=decode(raw.substr(end));
      } else if(tokens[i].kind==K::Identifier) {
        unit=decode(tokens[i++].text);
        if(!plus&&(unit=="odd"||unit=="even")) {
          skip();if(tokens[i].kind!=K::End)fail();
          return {2,unit=="odd"?1:0};
        }
        if(!plus&&unit.starts_with("-n")) {a=-1;unit.erase(0,1);}
      } else fail();
      if(!unit.starts_with('n'))fail();
      auto suffix=std::string_view(unit).substr(1);
      skip();
      if(!suffix.empty()) {
        if(suffix.front()!='-')fail();
        if(suffix.size()>1) {
          if(!digits(suffix.substr(1))||tokens[i].kind!=K::End)fail();
          return {a,formulaInteger(suffix)};
        }
        if(tokens[i].kind!=K::Number||!digits(tokens[i].text))fail();
        auto b=formulaInteger("-"+std::string(tokens[i++].text));
        skip();if(tokens[i].kind!=K::End)fail();return {a,b};
      }
      if(tokens[i].kind==K::End)return {a,0};
      std::int32_t b{};
      if(tokens[i].kind==K::Number) {
        auto raw=tokens[i++].text;
        if(raw.empty()||(raw.front()!='+'&&raw.front()!='-')||!digits(raw.substr(1)))fail();
        b=formulaInteger(raw);
      } else if(tokens[i].kind==K::Delimiter&&(tokens[i].text=="+"||tokens[i].text=="-")) {
        auto sign=tokens[i++].text;skip();
        if(tokens[i].kind!=K::Number||!digits(tokens[i].text))fail();
        b=formulaInteger(std::string(sign)+std::string(tokens[i++].text));
      } else fail();
      skip();if(tokens[i].kind!=K::End)fail();
      return {a,b};
    }
    std::optional<StructuralKind> structuralKind(std::string_view pseudo) {
      using K=StructuralKind;
      if(pseudo=="empty")return K::Empty;
      if(pseudo=="first-child")return K::First;
      if(pseudo=="last-child")return K::Last;
      if(pseudo=="only-child")return K::Only;
      if(pseudo=="first-of-type")return K::FirstOfType;
      if(pseudo=="last-of-type")return K::LastOfType;
      if(pseudo=="only-of-type")return K::OnlyOfType;
      if(pseudo=="nth-child")return K::Nth;
      if(pseudo=="nth-last-child")return K::NthLast;
      if(pseudo=="nth-of-type")return K::NthOfType;
      if(pseudo=="nth-last-of-type")return K::NthLastOfType;
      return {};
    }
    bool functionalStructure(StructuralKind kind) {
      return kind==StructuralKind::Nth||kind==StructuralKind::NthLast||
        kind==StructuralKind::NthOfType||kind==StructuralKind::NthLastOfType;
    }
    } // namespace

    bool NthPattern::matches(size_t index) const {
      if(!index || std::uint64_t(index)>std::uint64_t(std::numeric_limits<std::int64_t>::max())-std::uint64_t(std::numeric_limits<std::int32_t>::max())-1)return false;
      const auto delta=static_cast<std::int64_t>(index)-b;
      if(!a)return !delta;
      return (a>0?delta>=0:delta<=0)&&delta%a==0;
    }

    bool CompoundSelector::matchesStructure(const StructuralPosition& pos) const {
      return std::ranges::all_of(structural,[&](const auto& test) {
        using K=StructuralKind;
        if(test.filter)return true; // evaluated against the logical sibling list
        switch(test.kind) {
          case K::Empty:return pos.empty;
          case K::First:return pos.first==1;
          case K::Last:return pos.last==1;
          case K::Only:return pos.first==1&&pos.last==1;
          case K::FirstOfType:return pos.firstOfType==1;
          case K::LastOfType:return pos.lastOfType==1;
          case K::OnlyOfType:return pos.firstOfType==1&&pos.lastOfType==1;
          case K::Nth:return test.pattern.matches(pos.first);
          case K::NthLast:return test.pattern.matches(pos.last);
          case K::NthOfType:return test.pattern.matches(pos.firstOfType);
          case K::NthLastOfType:return test.pattern.matches(pos.lastOfType);
        }
        return false;
      });
    }

    namespace {
    std::string asciiLower(std::string_view value) {
      std::string result(value);
      for(auto& c:result)if(c>='A'&&c<='Z')c+='a'-'A';
      return result;
    }
    bool attributeValueInsensitive(std::string_view name) {
      // HTML enumerated portable fields, not freeform attributes.
      return name=="dir"||name=="lang"||name=="type"||name=="scope";
    }
    }

    SelectorAttributes widgetSelectorAttributes(Type type,std::string_view id,
      const std::vector<std::string>& classes,std::string_view formName,
      std::optional<Direction> direction,bool enabled,bool visible,bool checked,bool open,
      const DataAttributes& custom,const std::optional<std::string>& language) {
      auto fields=custom;
      if(!id.empty())fields.emplace_back("id",id);
      if(!classes.empty()) {
        std::string joined;
        for(const auto& name:classes) {
          if(!joined.empty())joined+=' ';
          joined+=name;
        }
        if(!joined.empty())fields.emplace_back("class",std::move(joined));
      }
      if(!formName.empty())fields.emplace_back("name",formName);
      if(direction)fields.emplace_back("dir",*direction==Direction::RightToLeft?"rtl":"ltr");
      if(language)fields.emplace_back("lang",*language);
      if(!enabled)fields.emplace_back("disabled","");
      if(!visible)fields.emplace_back("hidden","");
      if(checked&&(type==Type::CheckBox||type==Type::RadioButton||type==Type::Switch))
        fields.emplace_back("checked","");
      if(open&&(type==Type::Details||type==Type::Dialog))fields.emplace_back("open","");
      return fields;
    }

    bool AttributeTest::matches(const SelectorAttributes& fields) const {
      auto attribute=std::ranges::find(fields,name,&SelectorAttributes::value_type::first);
      if(attribute==fields.end())return false;
      if(operation==AttributeOperator::Exists)return true;
      const bool insensitive=casing==AttributeCase::Insensitive||
        (casing==AttributeCase::Default&&attributeValueInsensitive(name));
      auto actual=insensitive?asciiLower(attribute->second):attribute->second;
      auto wanted=insensitive?asciiLower(value):value;
      constexpr std::string_view spaces=" \t\n\r\f";
      switch(operation) {
        case AttributeOperator::Exists:return true;
        case AttributeOperator::Equal:return actual==wanted;
        case AttributeOperator::Word: {
          if(wanted.empty()||wanted.find_first_of(spaces)!=wanted.npos)return false;
          std::string_view rest=actual;
          for(auto first=rest.find_first_not_of(spaces);first!=rest.npos;first=rest.find_first_not_of(spaces)) {
            rest.remove_prefix(first);
            auto end=rest.find_first_of(spaces);
            if(rest.substr(0,end)==wanted)return true;
            if(end==rest.npos)break;
            rest.remove_prefix(end);
          }
          return false;
        }
        case AttributeOperator::Dash:return actual==wanted||
          (actual.size()>wanted.size()&&actual.starts_with(wanted)&&actual[wanted.size()]=='-');
        case AttributeOperator::Prefix:return !wanted.empty()&&actual.starts_with(wanted);
        case AttributeOperator::Suffix:return !wanted.empty()&&actual.ends_with(wanted);
        case AttributeOperator::Substring:return !wanted.empty()&&actual.contains(wanted);
      }
      return false;
    }

    bool CompoundSelector::matchesAttributes(const SelectorAttributes& fields) const {
      return std::ranges::all_of(attributes,[&](const auto& test){return test.matches(fields);});
    }

    namespace {
    Specificity maximumRank(const CssSelector& selector) {
      Specificity rank{};
      for(const auto& arm:selector.arms)rank=std::max(rank,arm.rank);
      return rank;
    }
    void addRank(Specificity& a,const Specificity& b) {
      for(size_t n=0;n<a.size();++n)a[n]+=b[n];
    }
    CssSelector parseSelectorImpl(std::string_view selector,unsigned depth,bool inHas,bool relative=false,bool strict=false);
    CssSelector parseForgiving(std::string_view text,unsigned depth,bool inHas) {
      CssSelector result;
      auto lexed=css::lex(text);
      if(!lexed)throw std::invalid_argument(lexed.error().message);
      using K=css::TokenKind;
      size_t start=0;
      unsigned nesting=0;
      for(const auto& token:*lexed) {
        if(token.kind==K::OpenBracket||token.kind==K::OpenParen)++nesting;
        else if(token.kind==K::CloseBracket||token.kind==K::CloseParen) {
          if(nesting)--nesting;
        }
        if((!nesting&&token.kind==K::Comma)||token.kind==K::End) {
          const auto end=token.kind==K::End?text.size():size_t(token.text.data()-text.data());
          try {
            auto arm=parseSelectorImpl(text.substr(start,end-start),depth,inHas);
            for(auto& chain:arm.arms)result.arms.emplace_back(std::move(chain));
          } catch(const std::invalid_argument&) {
            // Invalid arms in :is/:where are ignored, including their specificity.
          }
          if(result.arms.size()>256)throw std::invalid_argument("Too many selectors in list");
          start=end+1;
        }
      }
      return result;
    }
    CssSelector parseSelectorImpl(std::string_view selector,unsigned depth,bool inHas,bool relative,bool strict) {
      if(depth>16)throw std::invalid_argument("CSS selector nesting exceeds 16 levels");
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
      auto relation=[](std::string_view text){
        return text==">"?Combinator::Child:text=="+"?Combinator::AdjacentSibling:Combinator::SubsequentSibling;
      };
      auto explicitRelation=[&]{return ts[i].kind==K::Delimiter&&(ts[i].text==">"||ts[i].text=="+"||ts[i].text=="~");};
      auto argument=[&]() {
        if(ts[i].kind!=K::OpenParen)reject();
        const auto* start=ts[i++].text.data()+1;
        std::vector<K> nesting;
        while(ts[i].kind!=K::End) {
          const auto kind=ts[i].kind;
          if(kind==K::OpenParen) nesting.push_back(K::CloseParen);
          else if(kind==K::OpenBracket) nesting.push_back(K::CloseBracket);
          else if(kind==K::CloseParen||kind==K::CloseBracket) {
            if(nesting.empty()) {
              if(kind!=K::CloseParen)reject();
              std::string_view result(start,size_t(ts[i++].text.data()-start));
              return result;
            }
            if(nesting.back()!=kind)reject();
            nesting.pop_back();
          }
          ++i;
        }
        reject();
        return std::string_view{};
      };
      ComplexSelector chain;
      while(true) {
        trivia(i);
        if(relative&&chain.compounds.empty()&&explicitRelation()) {
          chain.leading=relation(ts[i++].text);
          trivia(i);
        }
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
          } else if(ts[i].kind==K::OpenBracket) {
            ++i;trivia(i);
            if(ts[i].kind!=K::Identifier)reject();
            AttributeTest test{.name=asciiLower(identifier(ts[i++].text))};
            trivia(i);
            if(ts[i].kind!=K::CloseBracket) {
              if(ts[i].kind!=K::Delimiter)reject();
              const auto symbol=ts[i++].text;
              if(symbol=="=")test.operation=AttributeOperator::Equal;
              else {
                if(symbol=="~")test.operation=AttributeOperator::Word;
                else if(symbol=="|")test.operation=AttributeOperator::Dash;
                else if(symbol=="^")test.operation=AttributeOperator::Prefix;
                else if(symbol=="$")test.operation=AttributeOperator::Suffix;
                else if(symbol=="*")test.operation=AttributeOperator::Substring;
                else reject();
                comments();
                if(ts[i].kind!=K::Delimiter||ts[i].text!="=")reject();
                ++i;
              }
              trivia(i);
              if(ts[i].kind==K::Identifier)test.value=identifier(ts[i++].text);
              else if(ts[i].kind==K::String) {
                auto value=css::stringValue(ts[i++].text);
                if(!value)reject();
                test.value=std::move(*value);
              } else reject();
              trivia(i);
              if(ts[i].kind==K::Identifier) {
                const auto flag=asciiLower(identifier(ts[i++].text));
                if(flag=="i")test.casing=AttributeCase::Insensitive;
                else if(flag=="s")test.casing=AttributeCase::Sensitive;
                else reject();
                trivia(i);
              }
            }
            if(ts[i].kind!=K::CloseBracket)reject();
            ++i;arm.attributes.push_back(std::move(test));++arm.rank[1];
          } else if(ts[i].kind==K::Colon) {
            ++i;comments();
            const bool doubleColon=ts[i].kind==K::Colon;
            if(doubleColon){++i;comments();}
            if(ts[i].kind!=K::Identifier)reject();
            auto pseudo=identifier(ts[i++].text);
            for(auto& c:pseudo)if(c>='A'&&c<='Z')c+='a'-'A';
            if(pseudo=="before"||pseudo=="after"||((pseudo=="placeholder"||pseudo=="marker"||pseudo=="backdrop")&&doubleColon)) {
              if(depth||relative||chain.pseudo!=PseudoElement::None)reject();
              chain.pseudo=pseudo=="before"?PseudoElement::Before:pseudo=="after"?PseudoElement::After:pseudo=="placeholder"?PseudoElement::Placeholder:pseudo=="marker"?PseudoElement::Marker:PseudoElement::Backdrop;
              ++arm.rank[2];present=true;comments();break;
            }
            if(doubleColon)reject();
            if(pseudo=="is"||pseudo=="where"||pseudo=="not"||pseudo=="has") {
              const auto raw=argument();
              const auto kind=pseudo=="is"?FunctionalKind::Is:pseudo=="where"?FunctionalKind::Where:
                pseudo=="not"?FunctionalKind::Not:FunctionalKind::Has;
              if(kind==FunctionalKind::Has&&inHas)reject();
              auto nested=(!strict&&(kind==FunctionalKind::Is||kind==FunctionalKind::Where))
                ?parseForgiving(raw,depth+1,inHas)
                :parseSelectorImpl(raw,depth+1,inHas||kind==FunctionalKind::Has,kind==FunctionalKind::Has,strict);
              if(kind!=FunctionalKind::Where)addRank(arm.rank,maximumRank(nested));
              arm.functions.push_back({kind,std::make_shared<CssSelector>(std::move(nested))});
            } else if(pseudo=="lang") {
              auto args=css::lex(argument());
              if(!args)reject();
              std::vector<std::string> ranges;
              bool expectRange=true;
              for(const auto& token:*args) {
                if(token.kind==K::Whitespace||token.kind==K::Comment)continue;
                if(token.kind==K::End)break;
                if(expectRange) {
                  if(token.kind==K::Identifier)ranges.push_back(identifier(token.text));
                  else if(token.kind==K::String) {
                    auto value=css::stringValue(token.text);if(!value)reject();
                    ranges.push_back(std::move(*value));
                  } else reject();
                } else if(token.kind!=K::Comma)reject();
                expectRange=!expectRange;
              }
              if(expectRange||ranges.empty())reject();
              arm.languages.push_back(std::move(ranges));++arm.rank[1];
            } else if(pseudo=="dir") {
              auto args=css::lex(argument());
              if(!args)reject();
              std::optional<std::string> direction;
              for(const auto& token:*args) {
                if(token.kind==K::Whitespace||token.kind==K::Comment)continue;
                if(token.kind==K::End)break;
                if(direction||token.kind!=K::Identifier)reject();
                direction=asciiLower(identifier(token.text));
              }
              if(!direction||(strict&&*direction!="ltr"&&*direction!="rtl"))reject();
              arm.directions.push_back(*direction);++arm.rank[1];
            } else if(auto kind=structuralKind(pseudo)) {
              StructuralTest test{*kind};
              if(functionalStructure(*kind)) {
                auto raw=argument();
                auto args=css::lex(raw);
                if(!args)reject();
                const char* of=nullptr;
                size_t after=0;
                for(size_t n=0;n<args->size();++n) {
                  const auto& token=(*args)[n];
                  if(token.kind==K::Identifier&&asciiLower(identifier(token.text))=="of") {
                    of=token.text.data();after=size_t(of-raw.data())+token.text.size();break;
                  }
                }
                if(of) {
                  if(*kind!=StructuralKind::Nth&&*kind!=StructuralKind::NthLast)reject();
                  test.pattern=parseFormula(raw.substr(0,size_t(of-raw.data())));
                  auto nested=parseSelectorImpl(raw.substr(after),depth+1,inHas,false,strict);
                  addRank(arm.rank,maximumRank(nested));
                  test.filter=std::make_shared<CssSelector>(std::move(nested));
                } else test.pattern=parseFormula(raw);
              }
              arm.structural.push_back(std::move(test));
              ++arm.rank[1];
            } else {
              if(pseudo!="root"&&pseudo!="focus"&&pseudo!="focus-visible"&&pseudo!="focus-within"&&pseudo!="scope"
                 &&pseudo!="enabled"&&pseudo!="disabled"&&pseudo!="checked"
                 &&pseudo!="required"&&pseudo!="optional"&&pseudo!="read-only"&&pseudo!="read-write"
                 &&pseudo!="placeholder-shown"&&pseudo!="open"&&pseudo!="popover-open"&&pseudo!="modal"
                 &&pseudo!="valid"&&pseudo!="invalid"&&pseudo!="user-valid"&&pseudo!="user-invalid"
                 &&pseudo!="in-range"&&pseudo!="out-of-range"&&pseudo!="hover"&&pseudo!="active"
                 &&pseudo!="any-link"&&pseudo!="link"&&pseudo!="visited"&&pseudo!="default"&&pseudo!="indeterminate")reject();
              arm.pseudos.push_back(std::move(pseudo));
              ++arm.rank[1];
            }
          } else break;
          present=true;comments();
          if(++count>256)throw std::invalid_argument("Too many simple selectors");
        }
        if(!present)reject();
        const bool whitespace=trivia(i);
        for(size_t n=0;n<chain.rank.size();++n) chain.rank[n]+=arm.rank[n];
        chain.compounds.push_back(std::move(arm));
        if(chain.compounds.size()>64)throw std::invalid_argument("Too many selector compounds");
        if(chain.pseudo!=PseudoElement::None&&ts[i].kind!=K::End&&ts[i].kind!=K::Comma)reject();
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
    } // namespace

    std::optional<Direction> firstStrongDirection(std::string_view text) {
      struct Range { uint32_t last; uint8_t kind; };
      static constexpr Range ranges[]={
#include "bidi_ranges.inc"
      };
      for(size_t i=0;i<text.size();) {
        const auto lead=static_cast<unsigned char>(text[i++]);
        uint32_t cp=lead;
        if(lead>=128) {
          unsigned count=lead>=0xc2&&lead<=0xdf?1:lead>=0xe0&&lead<=0xef?2:lead>=0xf0&&lead<=0xf4?3:0;
          if(!count||i+count>text.size())continue;
          cp=lead&(0x7f>>(count+1));
          bool valid=true;
          for(unsigned j=0;j<count;++j) {
            const auto c=static_cast<unsigned char>(text[i+j]);
            if((c&0xc0)!=0x80){valid=false;break;}
            cp=(cp<<6)|(c&0x3f);
          }
          if(!valid)continue;
          i+=count;
          if(cp<(count==1?0x80u:count==2?0x800u:0x10000u)||(cp>=0xd800&&cp<=0xdfff)||cp>0x10ffff)continue;
        }
        const auto found=std::ranges::lower_bound(ranges,cp,{},&Range::last);
        if(found->kind==1)return Direction::LeftToRight;
        if(found->kind==2)return Direction::RightToLeft;
      }
      return {};
    }

    CssSelector parseSelector(std::string_view selector) { return parseSelectorImpl(selector,0,false); }

    bool supportsSelector(std::string_view source) {
      try {
        const auto selector=parseSelectorImpl(source,0,false,false,true);
        if(selector.arms.size()!=1)return false;
        const auto& chain=selector.arms.front();
        if(chain.pseudo==PseudoElement::None)return true;
        const auto& subject=chain.compounds.back();
        // Keep the same explicit originating-widget restrictions applied
        // by the native stylesheet compilers.
        return !subject.inlineType&&subject.typeName!="html"&&
          (!subject.type||presentationHost(chain.pseudo,*subject.type));
      } catch(const std::invalid_argument&) {
        return false;
      }
    }


    namespace {
      std::optional<std::string> generatedString(std::string_view value) {
        auto tokens=css::lex(value);
        if(!tokens)throw std::invalid_argument("Invalid generated content");
        std::string text;bool found=false;
        for(const auto& t:*tokens) {
          using K=css::TokenKind;
          if(t.kind==K::Whitespace||t.kind==K::Comment||t.kind==K::End)continue;
          if(t.kind==K::Identifier&&!found) {
            const auto keyword=css::identifierName(t.text);
            if(keyword&&(asciiLower(*keyword)=="normal"||asciiLower(*keyword)=="none")) {
              // No additional tokens may accompany a suppressing keyword.
              if(std::ranges::count_if(*tokens,[](const auto& tok){
                return tok.kind!=K::Whitespace&&tok.kind!=K::Comment&&tok.kind!=K::End;
              })==1)return {};
            }
          }
          if(t.kind!=K::String)throw std::invalid_argument("Generated content currently requires CSS strings or none/normal");
          auto decoded=css::stringValue(t.text);
          if(!decoded)throw std::invalid_argument("Invalid generated content string");
          core::validateInlineUtf8(*decoded);text+=*decoded;found=true;
        }
        if(!found)throw std::invalid_argument("Missing generated content");
        return std::optional(std::move(text));
      }
      bool generatedBoxProperty(std::string_view name) {
        return name=="background-color"||name=="padding"||name=="padding-top"||
          name=="padding-right"||name=="padding-bottom"||name=="padding-left"||
          name=="width"||name=="height"||name=="min-width"||name=="min-height"||
          name=="max-width"||name=="max-height"||name=="border-radius"||
          (name.starts_with("border-")&&name.ends_with("-radius")&&supportsBasicDeclaration(name))||
          (logicalDeclaration(name)&&(name.starts_with("padding-")||name.ends_with("-size")||name.ends_with("-radius")));
      }
      bool uniformGeneratedRadius(const BasicCssStyle& style) {
        return std::ranges::none_of(style.frame.radiusAxes,[](const auto& r){return r.relativeOrElliptical();}) && std::ranges::all_of(style.frame.corners,[&](auto r){return r==style.frame.corners.front();});
      }

      struct PseudoValue {
        const css::Node* declaration{};
        std::optional<std::string> value;
      };
      css::CustomProperties pseudoVariables(const std::vector<RankedCssNode>& declarations,
          const css::CustomProperties& inherited,const FontLengthReferences& fonts,const css::RegisteredProperties& registry,const SystemColorResolver& resolver) {
        const auto environment=cssEnvironment(fonts.viewport);
        if(registry.empty())return computeLayerVariables(declarations,inherited,environment);
        RegisteredCssReferences refs;
        refs.viewport=fonts.viewport;
        refs.elementFont=[&]{return fonts.element;};refs.rootFont=[&]{return fonts.root;};
        refs.elementMetrics=fonts.elementMetrics;refs.rootMetrics=fonts.rootMetrics;
        refs.elementLine=fonts.elementLine;refs.rootLine=fonts.rootLine;
        refs.colors.darkScheme=[&]{return std::optional(fonts.darkScheme);};
        refs.colors.system=[&](SystemColor role){return resolver?computedSrgb(resolver(role)):std::nullopt;};
        auto layers=registeredVariableLayers(declarations);
        css::detail::RegisteredPropertyEvaluation evaluation(std::move(layers.specified),
          inherited,environment,registry,[&](const auto& property,std::string_view value,bool initial,const auto& deps,auto&){
            return registeredPrimitiveValue(property,value,initial,deps,refs);
          },std::move(layers.fallbacks));
        return evaluation.all();
      }
      PseudoValue winningPseudoValue(const std::vector<RankedCssNode>& declarations,
        const css::CustomProperties& inherited,std::string_view property,const FontLengthReferences& fonts,const css::RegisteredProperties& registry,const SystemColorResolver& resolver) {
        const auto environment=cssEnvironment(fonts.viewport);
        auto properties=pseudoVariables(declarations,inherited,fonts,registry,resolver);
        const bool rollback=hasComputedLayerRollback(declarations,properties,environment);
        PseudoValue winner;const PseudoValue origin;
        applyLayerCascade(winner,origin,declarations,rollback,[&](auto& state,const auto& ranked,const auto& lower) {
          const auto* d=ranked.node;
          if(!d||d->name!=property)return;
          auto value=css::hasSubstitution(d->value)?css::substituteFunctions(d->value,properties,environment):std::optional(d->value);
          if(value&&layerRollbackKeyword(*value))state=lower;
          else state={d,std::move(value)};
        });
        return winner;
      }
      std::optional<ForcedColorAdjust> pseudoAdjustment(const std::optional<std::string>& value) {
        if(!value)return {};
        const auto keyword=css::detail::colorKeyword(*value);
        if(keyword=="auto"||keyword=="initial")return ForcedColorAdjust::Auto;
        if(keyword=="none")return ForcedColorAdjust::None;
        if(keyword=="preserve-parent-color")return ForcedColorAdjust::PreserveParentColor;
        // Inherit, unset, revert and invalid computed values inherit the host.
        return {};
      }
      PseudoColor pseudoForeground(const css::Node& declaration,
        const std::optional<std::string>& value,std::optional<Color> initialForeground,const SystemColorResolver& resolver,const FontLengthReferences& fonts,
        const std::optional<ComputedColor>& inheritedForeground) {
        if(!value)return {};
        const auto keyword=css::detail::colorKeyword(*value);
        if(keyword=="initial")return {true,initialForeground,computedSrgb(initialForeground),{},false};
        if(keyword=="currentcolor"||keyword=="inherit"||keyword=="unset"||keyword=="revert")return {};
        try {
          auto resolved=declaration;resolved.value=*value;BasicCssStyle color;
          if(applyBasicDeclaration(color,resolved,fonts)) {
            color.resolveSystemColors(resolver);
            color.resolveForegroundExpression(inheritedForeground?inheritedForeground:computedSrgb(initialForeground));
            return {true,color.foreground,color.foregroundValue,color.foregroundComputedSystem,false};
          }
        } catch(const std::invalid_argument&) {}
        return {};
      }
    }

    void validateGeneratedDeclarations(const css::Node& rule,bool boxStyles) {
      for(const auto& d:rule.children) {
        if(d.kind!=css::NodeKind::Declaration)
          throw std::invalid_argument("Generated text requires simple declarations");
        if(d.name!="content"&&d.name!="color"&&d.name!="forced-color-adjust"&&!css::customPropertyName(d.name)&&
           !(boxStyles&&generatedBoxProperty(d.name)))
          throw std::invalid_argument("Unsupported generated-text declaration: "+d.name);
        if(!css::validSubstitutionSyntax(d.value))throw std::invalid_argument("Invalid generated content var()/env()");
        if(css::customPropertyName(d.name)||css::hasSubstitution(d.value))continue;
        const auto keyword=(d.name=="color"||d.name=="background-color"||d.name=="forced-color-adjust")?
          css::detail::colorKeyword(d.value).value_or(asciiLower(d.value)):asciiLower(d.value);
        if(keyword=="revert" || layerRollbackKeyword(d.value) || (d.name=="content" && (keyword=="initial"||keyword=="unset"||keyword=="inherit")) ||
           (generatedBoxProperty(d.name) && cssWideValue(keyword)) ||
           ((d.name=="color"||d.name=="forced-color-adjust") && cssWideValue(keyword)))continue;
        if(d.name=="forced-color-adjust") {
          BasicCssStyle probe;
          if(!applyBasicDeclaration(probe,d,validationFontLengths))
            throw std::invalid_argument("Unsupported pseudo forced-color-adjust value");
        } else if(d.name=="content") (void)generatedString(d.value);
        else if(generatedBoxProperty(d.name)) {
          BasicCssStyle probe;
          for(const auto& part:physicalDeclarations(d,Direction::LeftToRight,d.value))
            if(!applyBasicDeclaration(probe,part,validationFontLengths))
              throw std::invalid_argument("Unsupported generated box value");
        } else if(keyword!="currentcolor"&&keyword!="inherit"&&keyword!="unset") {
          if(cssWideValue(d.value))throw std::invalid_argument("Unsupported generated-text CSS-wide color");
          BasicCssStyle color;
          if(!applyBasicDeclaration(color,d,validationFontLengths))throw std::invalid_argument("Unsupported generated-text color");
        }
      }
    }

    GeneratedText resolveGeneratedText(const std::vector<RankedCssNode>& declarations,
      const css::CustomProperties& inherited,const BasicCssStyle& origin, const FontLengthReferences& fonts,
      std::optional<Color> initialForeground,const SystemColorResolver& resolver,const css::RegisteredProperties& registry) {
      const auto environment=cssEnvironment(fonts.viewport);
      auto properties=pseudoVariables(declarations,inherited,fonts,registry,resolver);
      const bool rollback=hasComputedLayerRollback(declarations,properties,environment);
      struct Presentation {GeneratedText result;BasicCssStyle box;};
      Presentation presentation;const Presentation authorBase;
      applyLayerCascade(presentation,authorBase,declarations,rollback,[&](auto& state,const auto& ranked,const auto& lower) {
        const auto* d=ranked.node;
        if(!d||(d->name!="content"&&d->name!="color"&&d->name!="forced-color-adjust"&&!generatedBoxProperty(d->name)))return;
        auto value=css::hasSubstitution(d->value)?css::substituteFunctions(d->value,properties,environment):std::optional(d->value);
        const bool layerReset=value&&layerRollbackKeyword(*value);
        if(d->name=="forced-color-adjust") {
          state.result.adjustment=layerReset?lower.result.adjustment:pseudoAdjustment(value);
        } else if(d->name=="content") {
          if(layerReset){state.result.text=lower.result.text;state.result.present=lower.result.present;return;}
          state.result.text.clear();state.result.present=false;
          try {
            if(value&&!cssWideValue(*value))if(auto text=generatedString(*value)) {
              state.result.text=std::move(*text);state.result.present=true;
            }
          } catch(const std::invalid_argument&) {}
        } else if(generatedBoxProperty(d->name)) {
          if(layerReset)value="revert";
          else if(d->name=="background-color"&&value)
            if(auto keyword=css::detail::colorKeyword(*value);keyword&&cssWideValue(*keyword))value=*keyword;
          applyLogicalDeclaration(state.box,{},origin,*d,std::move(value),
            origin.direction.value_or(Direction::LeftToRight),layerReset?&lower.box:&authorBase.box,fonts);
        } else {
          if(layerReset) {
            state.result.color=lower.result.color;state.result.colorValue=lower.result.colorValue;
            state.result.colorRole=lower.result.colorRole;state.result.colorInherits=lower.result.colorInherits;return;
          }
          const auto color=pseudoForeground(*d,value,initialForeground,resolver,fonts,
            origin.foregroundValue?origin.foregroundValue:computedSrgb(origin.foreground));
          state.result.color=color.color;state.result.colorValue=color.colorValue;
          state.result.colorRole=color.role;state.result.colorInherits=color.inherits;
        }
      });
      auto& result=presentation.result;
      auto& boxStyle=presentation.box;
      boxStyle.resolveSystemColors(resolver);
      const auto ink=result.colorValue?result.colorValue:
        result.color?computedSrgb(result.color):
        origin.foregroundValue?origin.foregroundValue:computedSrgb(origin.foreground);
      if(result.present)result.colorValue=ink;
      boxStyle.resolveContextColors(ink);
      result.background=boxStyle.backgroundCurrentColor?result.color?result.color:origin.foreground:boxStyle.background;
      result.backgroundCurrentColor=boxStyle.backgroundCurrentColor;
      result.backgroundRole=boxStyle.backgroundComputedSystem;
      result.backgroundValue=boxStyle.backgroundCurrentColor?ink:
        boxStyle.backgroundValue?boxStyle.backgroundValue:computedSrgb(result.background);
      result.padding=boxStyle.padding.value_or(Insets{});
      result.paddingPercentages=boxStyle.spacingPercentages.padding;result.paddingMath=boxStyle.spacingPercentages.paddingMath;
      result.limits=boxStyle.resolvedConstraints();
      result.width=boxStyle.width;result.height=boxStyle.height;
      result.minWidth=boxStyle.minWidth;result.maxWidth=boxStyle.maxWidth;
      result.minHeight=boxStyle.minHeight;result.maxHeight=boxStyle.maxHeight;
      result.percentages=boxStyle.percentages;
      if(uniformGeneratedRadius(boxStyle))result.radius=boxStyle.frame.corners.front().value_or(0);
      else result.cornerShape=boxStyle.frame;
      return result;
    }

    void validateColorPseudoDeclarations(const css::Node& rule) {
      validateGeneratedDeclarations(rule);
      for(const auto& declaration:rule.children)
        if(declaration.name!="color"&&declaration.name!="forced-color-adjust"&&!css::customPropertyName(declaration.name))
          throw std::invalid_argument("This presentation pseudo-element currently supports color and forced-color-adjust only");
    }
    PseudoColor resolvePseudoColor(const std::vector<RankedCssNode>& declarations,
      const css::CustomProperties& inherited,const ViewportUnitReferences& viewport,std::optional<Color> initialForeground,const SystemColorResolver& resolver,const FontLengthReferences& fonts,
      const std::optional<ComputedColor>& inheritedForeground,const css::RegisteredProperties& registry) {
      auto contextual=fonts;contextual.viewport=viewport;
      auto winner=winningPseudoValue(declarations,inherited,"color",contextual,registry,resolver);
      const auto adjustment=pseudoAdjustment(winningPseudoValue(declarations,inherited,
        "forced-color-adjust",contextual,registry,resolver).value);
      if(!winner.declaration || (winner.value&&css::detail::colorKeyword(*winner.value)=="revert")) {
        PseudoColor result;result.adjustment=adjustment;return result;
      }
      // A reverted hint must use the native placeholder appearance, not
      // the originating editor's foreground. Marker rollback is analogous.
      auto result=pseudoForeground(*winner.declaration,winner.value,initialForeground,resolver,fonts,inheritedForeground);
      result.specified=true;result.adjustment=adjustment;return result;
    }

    void validateBackdropDeclarations(const css::Node& rule) {
      validateGeneratedDeclarations(rule,true);
      for(const auto& declaration:rule.children)
        if(declaration.name!="background-color"&&declaration.name!="color"&&declaration.name!="forced-color-adjust"&&!css::customPropertyName(declaration.name))
          throw std::invalid_argument("Unsupported backdrop presentation property");
    }
    PseudoColor resolveBackdropColor(const std::vector<RankedCssNode>& declarations,
      const css::CustomProperties& inherited,const BasicCssStyle& origin,const ViewportUnitReferences& viewport,
      std::optional<Color> initialForeground,const SystemColorResolver& resolver,const FontLengthReferences& fonts,const css::RegisteredProperties& registry) {
      // CSS Position 4 inherits from the originating element, including
      // custom properties. The native UA scrim remains the author baseline.
      auto contextual=fonts;contextual.viewport=viewport;
      auto winner=winningPseudoValue(declarations,inherited,"background-color",contextual,registry,resolver);
      auto foreground=resolvePseudoColor(declarations,inherited,viewport,initialForeground,resolver,fonts,
        origin.foregroundValue?origin.foregroundValue:computedSrgb(origin.foreground),registry);
      if(!foreground.color) {
        foreground.color=origin.foreground;
        foreground.colorValue=origin.foregroundValue?origin.foregroundValue:computedSrgb(origin.foreground);
      }
      // Color/adjustment-only rules still influence the native default scrim.
      if(!winner.declaration || (winner.value&&css::detail::colorKeyword(*winner.value)=="revert")) {
        PseudoColor result;result.foreground=foreground.color;result.foregroundRole=foreground.role;
        result.foregroundInherits=foreground.inherits;result.adjustment=foreground.adjustment;return result;
      }
      BasicCssStyle box;
      auto value=winner.value;
      if(value)if(auto keyword=css::detail::colorKeyword(*value);keyword&&cssWideValue(*keyword))value=*keyword;
      applyComputedBasicDeclaration(box,{},origin,*winner.declaration,std::move(value),nullptr,fonts);
      box.resolveSystemColors(resolver);
      box.resolveContextColors(foreground.colorValue);
      const auto background=box.backgroundCurrentColor?foreground.color:box.background;
      const auto paint=background.value_or(Color{0,0,0,0});
      const auto exact=box.backgroundCurrentColor?foreground.colorValue:box.backgroundValue;
      return {true,paint,exact?exact:computedSrgb(paint),box.backgroundComputedSystem,false,
        box.backgroundCurrentColor,foreground.color,foreground.role,foreground.inherits,foreground.adjustment};
    }

    CssSelector CssSelector::forPseudo(PseudoElement kind) const {
      CssSelector result;
      for(auto arm:arms)if(arm.pseudo==kind) {
        arm.pseudo=PseudoElement::None;
        result.arms.push_back(std::move(arm));
      }
      return result;
    }

    bool CompoundSelector::matchesInline(core::InlineTag tag,std::string_view id,
      const std::vector<std::string>& classes,const SelectorAttributes& attributes,State state,bool scope) const {
      if(!(typeName.empty()||(inlineType&&typeName==core::inlineTagName(tag)))||!namesMatch(*this,id,classes))return false;
      for(const auto& pseudo:pseudos) {
        if(pseudo=="scope"&&scope)continue;
        if(pseudo=="read-only")continue;
        if(pseudo=="hover"&&state.cssHovered)continue;
        if(pseudo=="active"&&state.cssActive)continue;
        if(pseudo=="focus"&&state.focused)continue;
        if(pseudo=="focus-visible"&&state.focusVisible)continue;
        if(pseudo=="focus-within"&&state.focusWithin)continue;
        // Ladybyte's A requests navigation through an application callback.
        // Match only the actual safe href; do not observe or persist history.
        // Selectors 4 permits treating every hyperlink as unvisited.
        if((pseudo=="any-link"||pseudo=="link")&&tag==core::InlineTag::A&&
          std::ranges::any_of(attributes,[](const auto& entry){return entry.first=="href"&&core::safeInlineHref(entry.second);}))continue;
        return false;
      }
      return true;
    }

    namespace {
    // Match authored controls, not arbitrary disabled containers or their
    // implementation-specific subviews. A disabled container still disables
    // the controls below it through the shared effective enabled state.
    constexpr bool hasEnabledState(Type type) {
      switch(type) {
        case Type::Button: case Type::CheckBox: case Type::RadioButton: case Type::Switch:
        case Type::Slider: case Type::SpinBox: case Type::ComboBox: case Type::Select:
        case Type::TextInput: case Type::TextArea: case Type::ColorPicker: case Type::DatePicker:
        case Type::FileInput: case Type::Fieldset: return true;
        default: return false;
      }
    }
    constexpr bool isTextEditor(Type type) {
      return type==Type::TextInput||type==Type::TextArea;
    }
    constexpr bool isWritable(Type type,State state) {
      return (isTextEditor(type)||type==Type::SpinBox)&&!state.disabled&&!state.readOnly;
    }
    constexpr bool hasCheckedState(Type type) {
      return type==Type::CheckBox||type==Type::RadioButton||type==Type::Switch;
    }
    } // namespace

    bool CompoundSelector::matches(Type kind,std::string_view id,const std::vector<std::string>& classes,
      bool root,State state,bool scope) const {
      if((inlineType&&!type)||(typeName=="html"&&!root)||(type&&*type!=kind)||!namesMatch(*this,id,classes))return false;
      for(const auto& pseudo:pseudos) {
        if(pseudo=="root"&&!root)return false;
        if(pseudo=="scope"&&!scope)return false;
        if(pseudo=="focus"&&!state.focused)return false;
        if(pseudo=="focus-visible"&&!state.focusVisible)return false;
        if(pseudo=="focus-within"&&!state.focusWithin)return false;
        if(pseudo=="hover"&&!state.cssHovered)return false;
        if(pseudo=="active"&&!state.cssActive)return false;
        if(pseudo=="any-link"||pseudo=="link"||pseudo=="visited")return false;
        if(pseudo=="default"&&((kind!=Type::Button&&kind!=Type::CheckBox&&kind!=Type::RadioButton)||!state.defaultControl))return false;
        if(pseudo=="indeterminate"&&((kind!=Type::RadioButton&&kind!=Type::CheckBox&&kind!=Type::ProgressBar)||!state.indeterminate))return false;
        if(pseudo=="enabled"&&(!hasEnabledState(kind)||state.disabled))return false;
        if(pseudo=="disabled"&&(!hasEnabledState(kind)||!state.disabled))return false;
        if(pseudo=="checked"&&(!hasCheckedState(kind)||!state.checked||(kind==Type::CheckBox&&state.indeterminate)))return false;
        if(pseudo=="required"&&(!isTextEditor(kind)||!state.required))return false;
        if(pseudo=="optional"&&(!isTextEditor(kind)||state.required))return false;
        if(pseudo=="read-write"&&!isWritable(kind,state))return false;
        if(pseudo=="read-only"&&isWritable(kind,state))return false;
        if(pseudo=="placeholder-shown"&&(!isTextEditor(kind)||!state.placeholderShown))return false;
        if(pseudo=="in-range"||pseudo=="out-of-range") {
          if((kind!=Type::Slider&&kind!=Type::SpinBox)||state.disabled||
             state.rangeConstraint!=(pseudo=="in-range"?RangeConstraintState::InRange:RangeConstraintState::OutOfRange))
            return false;
        }
        if(pseudo=="user-valid"||pseudo=="user-invalid") {
          if(!isTextEditor(kind)||state.disabled||state.readOnly||!state.validationInteracted||
             state.validation!=(pseudo=="user-valid"?ValidationState::Valid:ValidationState::Invalid))return false;
        }
        if(pseudo=="valid"||pseudo=="invalid") {
          const bool applicable=(isTextEditor(kind)&&!state.disabled&&!state.readOnly)
            ||kind==Type::Form||kind==Type::Fieldset;
          if(!applicable||state.validation!=(pseudo=="valid"?ValidationState::Valid:ValidationState::Invalid))
            return false;
        }
        if(pseudo=="open"&&(!state.open||(kind!=Type::Details&&kind!=Type::Dialog&&kind!=Type::ComboBox&&kind!=Type::Select)))return false;
        if(pseudo=="popover-open"&&(kind!=Type::Popup||!state.popoverOpen))return false;
        if(pseudo=="modal"&&(kind!=Type::Dialog||!state.modal))return false;
      }
      return true;
    }
    std::optional<Specificity> CssSelector::matchingRank(Type kind,std::string_view id,
      const std::vector<std::string>& classes,bool root,State state,std::optional<bool> scope) const {
      std::optional<Specificity> rank;
      for(const auto& arm:arms)if(arm.pseudo==PseudoElement::None&&arm.compounds.size()==1&&arm.compounds.front().structural.empty()&&arm.compounds.front().attributes.empty()&&arm.compounds.front().languages.empty()&&arm.compounds.front().directions.empty()&&arm.compounds.front().functions.empty()&&arm.compounds.front().matches(kind,id,classes,root,state,scope.value_or(root))&&(!rank||arm.rank>*rank))rank=arm.rank;
      return rank;
    }
    std::optional<Specificity> CssSelector::matchingInlineRank(core::InlineTag tag,std::string_view id,
      const std::vector<std::string>& classes) const {
      std::optional<Specificity> rank;
      for(const auto& arm:arms)if(arm.pseudo==PseudoElement::None&&arm.compounds.size()==1&&arm.compounds.front().structural.empty()&&arm.compounds.front().attributes.empty()&&arm.compounds.front().languages.empty()&&arm.compounds.front().directions.empty()&&arm.compounds.front().functions.empty()&&arm.compounds.front().matchesInline(tag,id,classes)&&(!rank||arm.rank>*rank))rank=arm.rank;
      return rank;
    }
    namespace {
    // All nested selector evaluations share one lookup cache and work budget.
    // Relative selectors walk forward from their anchor, never outside scope.
    // RFC 4647 extended filtering for authored BCP 47 subtags. The caller
    // supplies canonical tags; no locale registry is needed by the UI.
    bool languageMatches(std::string_view language,std::string_view range) {
      if(language.empty()||range.empty())return language.empty()&&range.empty();
      auto split=[](std::string_view text) {
        std::vector<std::string> subtags;
        while(true) {
          const auto end=text.find('-');
          const auto token=text.substr(0,end);
          if(token.empty()||(token!="*"&&!std::ranges::all_of(token,[](char c){
            return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
          })))return std::vector<std::string>{};
          subtags.push_back(asciiLower(token));
          if(end==text.npos)return subtags;
          text.remove_prefix(end+1);
        }
      };
      const auto actual=split(language),wanted=split(range);
      if(actual.empty()||wanted.empty()||std::ranges::find(actual,"*")!=actual.end()||
         (wanted[0]!="*"&&wanted[0]!=actual[0]))return false;
      size_t i=1,j=1;
      while(i<wanted.size()) {
        if(wanted[i]=="*") {++i;continue;}
        if(j==actual.size())return false;
        if(wanted[i]==actual[j]) {++i;++j;continue;}
        if(actual[j].size()==1)return false; // extension singleton stops filtering
        ++j;
      }
      return true;
    }

    class TreeMatcher {
      const SelectorLookup& lookup_;
      SelectorKey scope_; // legacy component traversal boundary
      SelectorKey scopeAnchor_; // independent :scope binding for standard scopes
      size_t work_{};
      std::map<SelectorKey,SelectorNode,std::less<SelectorKey>> nodes_;
      std::map<const CssSelector*,std::map<SelectorKey,std::optional<Specificity>,std::less<SelectorKey>>,std::less<const CssSelector*>> ranks_;
      const SelectorNode& node(SelectorKey key) {
        auto it=nodes_.find(key);
        if(it==nodes_.end())it=nodes_.emplace(key,lookup_(key)).first;
        return it->second;
      }
      void spend() {
        if(++work_>1000000)throw std::length_error("CSS selector matching work limit");
      }
      bool filtered(const StructuralTest& test,SelectorKey key,const SelectorNode& value) {
        if(!rank(*test.filter,key))return false;
        if(!value.parent||key==scope_)return test.pattern.matches(1);
        const auto& all=node(value.parent).children;
        size_t position=0;
        if(test.kind==StructuralKind::Nth) {
          for(auto sibling:all) {
            spend();
            if(rank(*test.filter,sibling))++position;
            if(sibling==key)return test.pattern.matches(position);
          }
        } else {
          for(auto sibling:all|std::views::reverse) {
            spend();
            if(rank(*test.filter,sibling))++position;
            if(sibling==key)return test.pattern.matches(position);
          }
        }
        return false;
      }
      std::string language(SelectorKey key) {
        while(key) {
          spend();
          const auto& value=node(key);
          auto attr=std::ranges::find(value.attributes,std::string("lang"),&SelectorAttributes::value_type::first);
          if(attr!=value.attributes.end())return attr->second;
          if(!value.parent)return value.defaultLanguage;
          key=value.parent;
        }
        return {};
      }
      Direction direction(SelectorKey key) {
        const auto& original=node(key);
        auto own=std::ranges::find(original.attributes,std::string("dir"),&SelectorAttributes::value_type::first);
        if(own!=original.attributes.end()) {
          if(own->second=="rtl")return Direction::RightToLeft;
          if(own->second=="ltr")return Direction::LeftToRight;
        }
        // Inline isolates resolve their own text independently. Ordinary
        // inline children inherit the semantic direction of the text host.
        if(original.inlineTag==core::InlineTag::Bdi)
          return original.autoDirection.value_or(Direction::LeftToRight);
        if(original.inlineTag)
          return original.parent?direction(original.parent):original.defaultDirection;
        // An explicitly directed widget subtree suppresses text auto mode.
        auto ancestor=key;
        while(ancestor) {
          spend();
          const auto& value=node(ancestor);
          auto attr=std::ranges::find(value.attributes,std::string("dir"),&SelectorAttributes::value_type::first);
          if(attr!=value.attributes.end()) {
            if(attr->second=="rtl")return Direction::RightToLeft;
            if(attr->second=="ltr")return Direction::LeftToRight;
          }
          if(!value.parent)return original.autoDirection.value_or(value.defaultDirection);
          ancestor=value.parent;
        }
        return original.defaultDirection;
      }
      bool defaultSubmit(SelectorKey key,const SelectorNode& value) {
        if(value.inlineTag||value.type!=Type::Button||value.buttonRole!=ButtonRole::Submit)return false;
        auto form=value.parent;
        while(form&&node(form).type!=Type::Form){spend();form=node(form).parent;}
        if(!form)return false;
        // The first authored submit button owns :default, regardless of
        // disabled/hidden state. Styling does not change submission dispatch.
        std::vector<SelectorKey> pending;
        for(auto child:node(form).children|std::views::reverse)pending.push_back(child);
        while(!pending.empty()) {
          spend();const auto next=pending.back();pending.pop_back();
          const auto& candidate=node(next);
          if(candidate.type==Type::Form)continue;
          if(!candidate.inlineTag&&candidate.type==Type::Button&&candidate.buttonRole==ButtonRole::Submit)return next==key;
          for(auto child:candidate.children|std::views::reverse)pending.push_back(child);
        }
        return false;
      }
      bool radioIndeterminate(const SelectorNode& value) {
        if(value.inlineTag||value.type!=Type::RadioButton||value.state.checked)return false;
        if(!value.parent)return true;
        for(auto sibling:node(value.parent).children) {
          spend();const auto& peer=node(sibling);
          if(!peer.inlineTag&&peer.type==Type::RadioButton&&peer.radioGroup==value.radioGroup&&peer.state.checked)return false;
        }
        return true;
      }
      bool compound(const CompoundSelector& selector,SelectorKey key) {
        spend();
        const auto& value=node(key);
        if(!selector.matchesStructure(value.structure)||!selector.matchesAttributes(value.attributes))return false;
        auto state=value.state;
        if(value.type==Type::Button&&std::ranges::find(selector.pseudos,"default")!=selector.pseudos.end())state.defaultControl=defaultSubmit(key,value);
        if(value.type==Type::RadioButton&&std::ranges::find(selector.pseudos,"indeterminate")!=selector.pseudos.end())state.indeterminate=radioIndeterminate(value);
        const bool atScope=scopeAnchor_?key==scopeAnchor_:value.root;
        if(!(value.inlineTag?selector.matchesInline(*value.inlineTag,value.id,value.classes,value.attributes,state,atScope):
          selector.matches(value.type,value.id,value.classes,value.root,state,atScope)))return false;
        if(!selector.languages.empty()) {
          const auto tag=language(key);
          for(const auto& ranges:selector.languages)
            if(!std::ranges::any_of(ranges,[&](const auto& range){return languageMatches(tag,range);}))return false;
        }
        if(!selector.directions.empty()) {
          const auto actual=direction(key)==Direction::RightToLeft?"rtl":"ltr";
          if(!std::ranges::all_of(selector.directions,[&](const auto& expected){return expected==actual;}))return false;
        }
        for(const auto& structure:selector.structural)
          if(structure.filter&&!filtered(structure,key,value))return false;
        for(const auto& fn:selector.functions) {
          if(fn.kind==FunctionalKind::Has) {
            bool yes=false;
            for(const auto& arm:fn.selector->arms)
              if(relative(arm,key)){yes=true;break;}
            if(!yes)return false;
          } else {
            const bool yes=rank(*fn.selector,key).has_value();
            if(yes==(fn.kind==FunctionalKind::Not))return false;
          }
        }
        return true;
      }
      template<class Visit>
      bool forward(SelectorKey key,Combinator relation,Visit visit) {
        const auto& value=node(key);
        if(relation==Combinator::Child) {
          for(auto child:value.children){spend();if(visit(child))return true;}
        } else if(relation==Combinator::Descendant) {
          std::vector<SelectorKey> pending(value.children.rbegin(),value.children.rend());
          while(!pending.empty()) {
            spend();auto child=pending.back();pending.pop_back();
            if(visit(child))return true;
            const auto& children=node(child).children;
            pending.insert(pending.end(),children.rbegin(),children.rend());
          }
        } else if(key!=scope_&&value.parent) {
          const auto& children=node(value.parent).children;
          auto i=std::ranges::find(children,key);
          if(i==children.end())return false;
          for(++i;i!=children.end();++i) {
            spend();if(visit(*i))return true;
            if(relation==Combinator::AdjacentSibling)break;
          }
        }
        return false;
      }
      bool relative(const ComplexSelector& arm,SelectorKey anchor) {
        if(arm.compounds.empty())return false;
        std::vector<std::map<SelectorKey,bool,std::less<SelectorKey>>> memo(arm.compounds.size());
        auto walk=[&](auto&& self,size_t index,SelectorKey key)->bool {
          auto& cached=memo[index];
          if(auto i=cached.find(key);i!=cached.end())return i->second;
          const bool yes=compound(arm.compounds[index],key)&&
            (index+1==arm.compounds.size()||forward(key,arm.combinators[index],[&](auto child){return self(self,index+1,child);}));
          cached.emplace(key,yes);return yes;
        };
        return forward(anchor,arm.leading,[&](auto candidate){return walk(walk,0,candidate);});
      }
      bool absolute(const ComplexSelector& arm,SelectorKey target) {
        if(arm.compounds.empty())return false;
        std::vector<std::map<SelectorKey,bool,std::less<SelectorKey>>> memo(arm.compounds.size());
        auto match=[&](auto&& self,size_t i,SelectorKey key)->bool {
          if(!key)return false;
          auto& cached=memo[i];
          if(auto found=cached.find(key);found!=cached.end())return found->second;
          const auto& value=node(key);
          bool yes=compound(arm.compounds[i],key);
          if(yes&&i) {
            yes=false;
            if(key!=scope_) switch(arm.combinators[i-1]) {
              case Combinator::Child:yes=self(self,i-1,value.parent);break;
              case Combinator::AdjacentSibling:yes=self(self,i-1,value.previousSibling);break;
              case Combinator::Descendant:
                for(auto parent=value.parent;parent;parent=node(parent).parent) {
                  spend();if(self(self,i-1,parent)){yes=true;break;}
                  if(parent==scope_)break;
                }break;
              case Combinator::SubsequentSibling:
                for(auto sibling=value.previousSibling;sibling;sibling=node(sibling).previousSibling) {
                  spend();if(self(self,i-1,sibling)){yes=true;break;}
                  if(sibling==scope_)break;
                }break;
            }
          }
          cached.emplace(key,yes);return yes;
        };
        return match(match,arm.compounds.size()-1,target);
      }
    public:
      TreeMatcher(const SelectorLookup& lookup,SelectorKey scope,SelectorKey anchor=nullptr)
        :lookup_(lookup),scope_(scope),scopeAnchor_(anchor?anchor:scope){}
      std::optional<Specificity> rank(const CssSelector& selector,SelectorKey key) {
        if(!key)return {};
        auto& cached=ranks_[&selector];
        if(auto found=cached.find(key);found!=cached.end())return found->second;
        std::optional<Specificity> result;
        for(const auto& arm:selector.arms)
          if(arm.pseudo==PseudoElement::None&&(!result||arm.rank>*result)&&absolute(arm,key))result=arm.rank;
        cached.emplace(key,result);
        return result;
      }
    };
    } // namespace

    std::optional<Specificity> CssSelector::matchingTreeRank(SelectorKey target,
      const SelectorLookup& lookup,SelectorKey scope) const {
      // Pathological relative queries must not terminate the host UI.
      try { return TreeMatcher(lookup,scope).rank(*this,target); }
      catch(const std::length_error&) { return {}; }
    }
    std::optional<Specificity> CssSelector::matchingScopedTreeRank(SelectorKey target,
      const SelectorLookup& lookup,SelectorKey scopingRoot,SelectorKey componentBoundary) const {
      try { return TreeMatcher(lookup,componentBoundary,scopingRoot).rank(*this,target); }
      catch(const std::length_error&) { return {}; }
    }
    CssSelector parseScopedSelector(std::string_view source,bool scoped) {
      if(!scoped)return parseSelector(source);
      auto anchored=css::scopeSelectorText(source,true);
      if(!anchored)throw std::invalid_argument("Invalid scoped CSS selector");
      return parseSelector(*anchored);
    }

    ScopePath compileScopePath(const std::vector<const css::Node*>& nodes) {
      ScopePath result;
      for(const auto* node:nodes) {
        auto prelude=css::parseScopePrelude(node->value);
        if(!prelude)throw std::invalid_argument("Invalid @scope prelude");
        auto compile=[](const std::string& text,bool relative) {
          auto anchored=css::scopeSelectorText(text,relative);
          if(!anchored)throw std::invalid_argument("Invalid @scope selector list");
          auto parsed=parseSelector(*anchored);
          for(const auto& arm:parsed.arms)
            if(arm.pseudo!=PseudoElement::None)throw std::invalid_argument("Pseudo-elements cannot be @scope roots or limits");
          return parsed;
        };
        CompiledScope scope;
        if(prelude->start)scope.start=compile(*prelude->start,!result.empty());
        if(prelude->limit)scope.limit=compile(*prelude->limit,true);
        result.push_back(std::move(scope));
      }
      return result;
    }

    std::optional<ScopeMatchRank> matchScopedRule(const CssSelector& selector,const ScopePath& path,
      SelectorKey target,const SelectorLookup& lookup,SelectorKey boundary) {
      if(path.empty()) {
        auto rank=selector.matchingTreeRank(target,lookup,boundary);
        if(!rank)return {};
        if(!boundary)return ScopeMatchRank{*rank};
        // The Web adapter represents an attached LBX component sheet by
        // an outer @scope. Match its proximity as well as its boundary
        // so author scopes rooted at the same element tie by source order.
        std::size_t distance=0;
        for(auto key=target;key;key=lookup(key).parent) {
          if(key==boundary)return ScopeMatchRank{*rank,distance};
          if(++distance>2048)return {};
        }
        return {};
      }
      // Only ancestor roots can contain the subject. Retain all matching
      // roots per nesting level: a farther root can pass a different
      // limit or explicit :scope selector when a nearer one fails.
      std::vector<SelectorKey> ancestry;
      for(auto key=target;key;) {
        if(ancestry.size()>=2048)return {};
        ancestry.push_back(key);
        if(key==boundary)break;
        key=lookup(key).parent;
      }
      if(ancestry.empty()||(boundary&&ancestry.back()!=boundary))return {};
      std::vector<std::size_t> roots{ancestry.size()-1};
      std::size_t work=0;
      constexpr std::size_t maximumWork=65536;
      for(std::size_t level=0;level<path.size();++level) {
        const auto& group=path[level];
        std::vector<std::size_t> next;
        std::vector<bool> accepted(ancestry.size());
        for(auto outer:roots) {
          // Rootless nested @scope inherits the outer root. Top-level
          // rootless scopes use the component owner's root or document root.
          const auto first=group.start?std::size_t(0):outer;
          for(auto candidate=first;candidate<=outer;++candidate) {
            if(++work>maximumWork)return {};
            if(accepted[candidate])continue;
            auto root=ancestry[candidate];
            if(group.start&&!group.start->matchingScopedTreeRank(root,lookup,
                level?ancestry[outer]:nullptr,boundary))continue;
            bool excluded=false;
            if(group.limit)for(std::size_t descendant=0;descendant<=candidate;++descendant) {
              if(++work>maximumWork)return {};
              if(group.limit->matchingScopedTreeRank(ancestry[descendant],lookup,root,boundary)) {
                excluded=true;break;
              }
            }
            if(!excluded){accepted[candidate]=true;next.push_back(candidate);}
          }
        }
        roots=std::move(next);
        if(roots.empty())return {};
      }
      std::optional<ScopeMatchRank> best;
      for(auto distance:roots)
        if(auto rank=selector.matchingScopedTreeRank(target,lookup,ancestry[distance],boundary)) {
          ScopeMatchRank match{*rank,distance};
          if(!best||match>*best)best=match;
        }
      return best;
    }

    bool CssSelector::hasFunctionalTests() const {
      return std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.compounds,[](const auto& compound){
          // Even nonfunctional form pseudo-classes require a retained tree
          // to discover authored form order and actual direct radio peers.
          return !compound.functions.empty()||std::ranges::any_of(compound.structural,[](const auto& t){return bool(t.filter);})||
            std::ranges::any_of(compound.pseudos,[](const auto& p){return p=="default"||p=="indeterminate";});
        });
      });
    }
    bool CssSelector::hasAttributeTests() const {
      return hasFunctionalTests()||std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.compounds,[](const auto& compound){return !compound.attributes.empty()||!compound.languages.empty()||!compound.directions.empty();});});
    }
    bool CssSelector::hasDirectionTests() const {
      return std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.compounds,[](const auto& compound){
          return !compound.directions.empty()||
            std::ranges::any_of(compound.functions,[](const auto& fn){return fn.selector->hasDirectionTests();})||
            std::ranges::any_of(compound.structural,[](const auto& t){return t.filter&&t.filter->hasDirectionTests();});
        });
      });
    }
    bool CssSelector::hasStructuralTests() const {
      return hasFunctionalTests()||std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.compounds,[](const auto& compound){return !compound.structural.empty();});});
    }
    bool CssSelector::hasCombinators() const {
      return std::ranges::any_of(arms,[](const auto& arm){return !arm.combinators.empty();});
    }
    bool CssSelector::hasSiblingCombinators() const {
      return hasFunctionalTests()||std::ranges::any_of(arms,[](const auto& arm){
        return std::ranges::any_of(arm.combinators,[](auto relation){
          return relation==Combinator::AdjacentSibling||relation==Combinator::SubsequentSibling;});});
    }
    namespace {
    template<class Predicate>
    bool anyPseudo(const CssSelector& selector,Predicate predicate) {
      return std::ranges::any_of(selector.arms,[&](const auto& arm){
        return std::ranges::any_of(arm.compounds,[&](const auto& compound){
          return std::ranges::any_of(compound.pseudos,predicate)||
            std::ranges::any_of(compound.functions,[&](const auto& fn){return anyPseudo(*fn.selector,predicate);})||
            std::ranges::any_of(compound.structural,[&](const auto& test){return test.filter&&anyPseudo(*test.filter,predicate);});
        });
      });
    }
    } // namespace
    bool CssSelector::hasStatePseudo() const {
      return anyPseudo(*this,[](std::string_view pseudo){return pseudo!="root"&&pseudo!="scope";});
    }
    bool CssSelector::hasControlStatePseudo() const {
      return anyPseudo(*this,[](std::string_view pseudo){return pseudo=="enabled"||pseudo=="disabled"||pseudo=="checked"||
        pseudo=="required"||pseudo=="optional"||pseudo=="read-only"||pseudo=="read-write"||pseudo=="placeholder-shown"||
        pseudo=="open"||pseudo=="popover-open"||pseudo=="modal"||pseudo=="valid"||pseudo=="invalid"||pseudo=="user-valid"||pseudo=="user-invalid"||pseudo=="in-range"||pseudo=="out-of-range"||pseudo=="default"||pseudo=="indeterminate";});
    }
    bool CssSelector::hasValidationStatePseudo() const {
      return anyPseudo(*this,[](std::string_view pseudo){return pseudo=="valid"||pseudo=="invalid";});
    }
    bool CssSelector::hasPointerStatePseudo() const {
      return anyPseudo(*this,[](std::string_view pseudo){return pseudo=="hover"||pseudo=="active";});
    }
    bool CssSelector::hasFocusStatePseudo() const {
      return anyPseudo(*this,[](std::string_view pseudo){return pseudo=="focus"||pseudo=="focus-visible"||pseudo=="focus-within";});
    }
  }
}
