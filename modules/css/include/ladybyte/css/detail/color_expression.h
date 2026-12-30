#pragma once
#include <ladybyte/css/detail/color_interpolation.h>
#include <ladybyte/css/detail/color_operand.h>
#include <ladybyte/css/detail/light_dark.h>

namespace ladybyte::css::detail {
  // Relative colors operate in the destination function's numeric
  // coordinate system, rather than normalizing all keyword values to [0,1].
  // Keep the authored channel expressions for a deferred contextual origin.
  struct RelativeColor {
    FunctionalColorSpace space{FunctionalColorSpace::Srgb};
    bool rgb{}; // rgb() numbers use 0..255; color(srgb ...) uses 0..1
    bool alphaOnly{};
    std::array<std::string,3> channels;
    std::optional<std::string> alpha;
    LengthContext references;
    bool operator==(const RelativeColor&) const = default;
  };

  namespace relative_color_detail {
    using Space=FunctionalColorSpace;
    using C=color_function_detail::ChannelKind;
    using Channel=color_function_detail::Channel;
    struct Coordinates {
      std::array<std::string_view,3> names;
      std::array<double,3> numberScale;
      std::array<double,3> percentageScale;
    };

    inline Coordinates coordinates(const RelativeColor& relative) {
      switch(relative.space) {
        case Space::Hsl:return {{{"h","s","l"}},{{1.,100.,100.}},{{0.,1.,1.}}};
        case Space::Hwb:return {{{"h","w","b"}},{{1.,100.,100.}},{{0.,1.,1.}}};
        case Space::Lab:return {{{"l","a","b"}},{{1.,1.,1.}},{{100.,125.,125.}}};
        case Space::Lch:return {{{"l","c","h"}},{{1.,1.,1.}},{{100.,150.,0.}}};
        case Space::Oklab:return {{{"l","a","b"}},{{1.,1.,1.}},{{1.,.4,.4}}};
        case Space::Oklch:return {{{"l","c","h"}},{{1.,1.,1.}},{{1.,.4,0.}}};
        case Space::XyzD50:case Space::XyzD65:return {{{"x","y","z"}},{{1.,1.,1.}},{{1.,1.,1.}}};
        default:return {{{"r","g","b"}},{{relative.rgb?255.:1.,relative.rgb?255.:1.,relative.rgb?255.:1.}},{{1.,1.,1.}}};
      }
    }

    struct Binding {std::string_view name;std::optional<double> number;};
    inline std::optional<Channel> readChannel(std::string_view source,const LengthContext& references,
        std::span<const Binding> bindings) {
      // A standalone reference to a missing channel stays missing. The
      // same reference inside a calculation supplies the number zero.
      if(auto token=singleColorToken(source);token&&token->kind==TokenKind::Identifier) {
        auto spelling=colorKeyword(token->text);
        for(auto binding:bindings)if(spelling==binding.name)
          return binding.number?Channel{C::Number,*binding.number}:Channel{C::Missing};
      }
      std::array<std::pair<std::string_view,double>,4> numbers{};
      for(std::size_t n=0;n<bindings.size();++n)
        numbers[n]={bindings[n].name,bindings[n].number.value_or(0.)};
      return color_function_detail::channel(source,references,
        std::span<const std::pair<std::string_view,double>>(numbers.data(),bindings.size()));
    }

    inline std::optional<FunctionalColor> evaluate(const RelativeColor& relative,
        const FunctionalColor& origin) {
      auto converted=relative.alphaOnly?origin:interpolationColor(origin,relative.space);
      const auto coords=coordinates(relative);
      const auto hue=interpolation_detail::hueIndex(relative.space);
      std::array<Binding,4> bindings{};
      for(std::size_t n=0;n<3;++n) {
        bindings[n].name=coords.names[n];
        if(converted.channels[n])bindings[n].number=*converted.channels[n]*coords.numberScale[n];
      }
      bindings[3]={"alpha",converted.alpha};
      const auto scope=relative.alphaOnly?std::span<const Binding>(bindings.data()+3,1):
        std::span<const Binding>(bindings);
      FunctionalColor result=converted;
      if(!relative.alphaOnly) {
        result.legacy=false;
        result.explicitColor=true; // preserve out-of-range relative coordinates
        for(std::size_t n=0;n<3;++n) {
          auto value=readChannel(relative.channels[n],relative.references,scope);
          if(!value)return {};
          if(value->kind==C::Missing) {result.channels[n].reset();continue;}
          if(hue&&*hue==n) {
            if(value->kind==C::Percentage)return {};
            result.channels[n]=color_function_detail::hueDegrees(*value);
          } else {
            if(value->kind==C::Angle)return {};
            double coordinate=value->kind==C::Percentage?
              value->value/100.*coords.percentageScale[n]:value->value/coords.numberScale[n];
            // Color 5 preserves extended RGB/XYZ and opponent axes,
            // but Color 4 constrains the valid perceptual lightness and
            // chroma domain when computing the resulting color.
            const auto space=relative.space;
            if(n==0&&(space==Space::Lab||space==Space::Lch||space==Space::Oklab||space==Space::Oklch))
              coordinate=std::clamp(coordinate,0.,space==Space::Lab||space==Space::Lch?100.:1.);
            else if(n==1&&(space==Space::Lch||space==Space::Oklch))
              coordinate=std::max(0.,coordinate);
            result.channels[n]=coordinate;
          }
        }
      }
      if(relative.alpha) {
        auto value=readChannel(*relative.alpha,relative.references,scope);
        if(!value||value->kind==C::Angle)return {};
        if(value->kind==C::Missing)result.alpha.reset();
        else result.alpha=std::clamp(value->value/(value->kind==C::Percentage?100.:1.),0.,1.);
      }
      return result;
    }
  }

  // CSS Color 5 leaves the contrast metric to the user agent. Choose
  // black/white against the exact native sRGB paint (including gamut
  // mapping), using WCAG relative luminance; ties prefer white.
  // This is a solid-color comparison, not compositing against a page.
  inline FunctionalColor contrastColor(const FunctionalColor& background) {
    const auto rgb=projectSrgb(background);
    const auto linear=[](std::uint8_t channel) {
      return color_conversion::decodeSrgb(channel/255.);
    };
    const double luminance=.2126*linear(rgb.red)+.7152*linear(rgb.green)+.0722*linear(rgb.blue);
    const double blackContrast=(luminance+.05)/.05;
    const double whiteContrast=1.05/(luminance+.05);
    const std::uint8_t result=blackContrast>whiteContrast?0:255;
    return srgbColorValue(result,result,result);
  }

  // A chosen light-dark() branch, literal or semantic operand, or an
  // ordered weighted mix. Keep the tree until its actual contextual
  // operands are known; never substitute an arbitrary byte color.
  struct ColorExpression {
    std::optional<ColorOperand> operand;
    FunctionalColorSpace space{FunctionalColorSpace::Oklab};
    HueInterpolation hue{HueInterpolation::Shorter};
    std::vector<ColorExpression> children;
    std::optional<double> weight; // a child's normalized-input fraction
    std::optional<RelativeColor> relative;
    bool contrast{};
    bool operator==(const ColorExpression&) const = default;
  };

  inline std::optional<FunctionalColor> evaluateColorExpression(const ColorExpression& expression,
                                                                 const ColorLookup& lookup) {
    if(expression.operand)return resolveColorOperand(*expression.operand,lookup);
    if(expression.contrast) {
      if(expression.children.size()!=1)return {};
      auto background=evaluateColorExpression(expression.children.front(),lookup);
      if(!background)return {};
      return contrastColor(*background);
    }
    if(expression.relative) {
      if(expression.children.size()!=1)return {};
      auto origin=evaluateColorExpression(expression.children.front(),lookup);
      if(!origin)return {};
      return relative_color_detail::evaluate(*expression.relative,*origin);
    }
    std::vector<ColorMixItem> items;items.reserve(expression.children.size());
    for(const auto& child:expression.children) {
      auto value=evaluateColorExpression(child,lookup);
      if(!value)return {};
      items.push_back({std::move(*value),child.weight});
    }
    return mixColorValues(items,expression.space,expression.hue);
  }

  // System colors are computed at the originating element, even when
  // currentColor inside the same expression must remain deferred.
  inline bool freezeSystemOperands(ColorExpression& expression,const ColorLookup& lookup) {
    if(expression.operand) {
      if(std::holds_alternative<SystemColor>(*expression.operand))
        if(auto resolved=resolveColorOperand(*expression.operand,lookup)) {
          expression.operand=std::move(*resolved);return true;
        }
      return false;
    }
    bool changed=false;
    for(auto& child:expression.children)changed=freezeSystemOperands(child,lookup)||changed;
    return changed;
  }

  namespace color_expression_detail {
    using K=TokenKind;
    using Range=std::pair<std::size_t,std::size_t>;

    inline std::optional<FunctionalColorSpace> interpolationSpace(std::string_view keyword) {
      using Space=FunctionalColorSpace;
      constexpr std::pair<std::string_view,Space> polarAndLab[]={
        {"hsl",Space::Hsl},{"hwb",Space::Hwb},{"lab",Space::Lab},{"lch",Space::Lch},
        {"oklab",Space::Oklab},{"oklch",Space::Oklch}
      };
      for(auto [name,space]:polarAndLab)if(keyword==name)return space;
      return color_function_detail::predefinedSpace(keyword);
    }

    inline std::optional<HueInterpolation> hueMethod(std::string_view keyword) {
      if(keyword=="shorter")return HueInterpolation::Shorter;
      if(keyword=="longer")return HueInterpolation::Longer;
      if(keyword=="increasing")return HueInterpolation::Increasing;
      if(keyword=="decreasing")return HueInterpolation::Decreasing;
      return {};
    }

    inline std::optional<ColorExpression> expression(std::string_view source,const LengthContext& refs,
                                                   bool dark,unsigned depth) {
      if(source.size()>65536||depth>32)return {};
      if(auto leaf=parseColorOperand(source,refs))return ColorExpression{std::move(leaf)};
      auto lexed=lex(source);
      if(!lexed||lexed->size()>4096)return {};
      std::vector<Token> tokens;
      for(const auto& token:*lexed)
        if(token.kind!=K::Whitespace&&token.kind!=K::Comment&&token.kind!=K::End)
          tokens.push_back(token);
      if(tokens.size()<3||tokens[0].kind!=K::Identifier||tokens[1].kind!=K::OpenParen||
         tokens[0].range.end.offset!=tokens[1].range.begin.offset)return {};
      const auto name=colorKeyword(tokens[0].text);
      if(!name)return {};
      auto close=light_dark_detail::closing(tokens,1,tokens.size());
      if(!close||*close+1!=tokens.size())return {};
      auto span=[&](Range range){return light_dark_detail::span(source,tokens,range.first,range.second);};

      if(name=="contrast-color") {
        if(*close==2)return {};
        auto background=expression(span({2,*close}),refs,dark,depth+1);
        if(!background)return {};
        ColorExpression result;result.contrast=true;
        result.children.push_back(std::move(*background));return result;
      }

      // Relative syntax uses an origin followed by channel expressions,
      // not a comma-separated legacy argument list.
      if(name!="light-dark"&&name!="color-mix") {
        if(*close<=3||tokens[2].kind!=K::Identifier||colorKeyword(tokens[2].text)!="from")return {};
        RelativeColor relative;relative.references=refs;
        relative.alphaOnly=name=="alpha";
        relative.rgb=name=="rgb"||name=="rgba";
        const bool explicitColor=name=="color";
        if(relative.rgb)relative.space=FunctionalColorSpace::Srgb;
        else if(name=="hsla")relative.space=FunctionalColorSpace::Hsl;
        else if(!relative.alphaOnly&&!explicitColor) {
          auto chosen=interpolationSpace(*name);
          if(!chosen||color_function_detail::predefinedSpace(*name))return {};
          relative.space=*chosen;
        }
        std::size_t i=3;
        auto consume=[&]()->std::optional<Range> {
          if(i>=*close)return {};
          const auto start=i++;
          if(tokens[start].kind==K::Identifier&&i<*close&&tokens[i].kind==K::OpenParen&&
             tokens[start].range.end.offset==tokens[i].range.begin.offset) {
            auto end=light_dark_detail::closing(tokens,i,*close);
            if(!end)return {};
            i=*end+1;
          }
          return Range{start,i};
        };
        auto originRange=consume();
        if(!originRange)return {};
        auto origin=expression(span(*originRange),refs,dark,depth+1);
        if(!origin)return {};
        if(explicitColor) {
          if(i>=*close||tokens[i].kind!=K::Identifier)return {};
          auto keyword=colorKeyword(tokens[i++].text);
          auto chosen=keyword?color_function_detail::predefinedSpace(*keyword):std::nullopt;
          if(!chosen)return {};
          relative.space=*chosen;
        }
        if(!relative.alphaOnly)for(auto& channel:relative.channels) {
          auto range=consume();if(!range)return {};
          channel=span(*range);
        }
        if(i<*close&&tokens[i].kind==K::Delimiter&&tokens[i].text=="/") {
          ++i;auto range=consume();if(!range)return {};
          relative.alpha=span(*range);
        }
        if(i!=*close||(relative.alphaOnly&&!relative.alpha))return {};
        // Validate the grammar and typed math even if the actual origin
        // is contextual and cannot be evaluated until the cascade.
        FunctionalColor sample{relative.space,{.25,.5,.75},.5,false,true};
        if(!relative_color_detail::evaluate(relative,sample))return {};
        ColorExpression result;result.relative=std::move(relative);
        result.children.push_back(std::move(*origin));return result;
      }

      // Commas delimit arguments only at this function's own level.
      std::vector<Range> args;std::size_t begin=2;
      for(std::size_t i=begin;i<*close;++i) {
        if(tokens[i].kind==K::OpenParen) {
          auto nestedClose=light_dark_detail::closing(tokens,i,*close);
          if(!nestedClose)return {};
          i=*nestedClose;
        } else if(tokens[i].kind==K::Comma) {
          if(begin==i)return {};
          args.emplace_back(begin,i);begin=i+1;
        }
      }
      if(begin==*close)return {};
      args.emplace_back(begin,*close);
      if(name=="light-dark") {
        if(args.size()!=2)return {};
        auto light=expression(span(args[0]),refs,dark,depth+1);
        auto shade=expression(span(args[1]),refs,dark,depth+1);
        if(!light||!shade)return {};
        return dark?shade:light;
      }

      auto space=FunctionalColorSpace::Oklab;
      auto method=HueInterpolation::Shorter;
      std::size_t firstItem=0;
      const auto [start,end]=args.front();
      if(tokens[start].kind==K::Identifier&&colorKeyword(tokens[start].text)=="in") {
        if(end-start!=2&&end-start!=4)return {};
        const auto keyword=colorKeyword(tokens[start+1].text);
        if(!keyword)return {};
        auto chosen=interpolationSpace(*keyword);
        if(!chosen)return {};
        space=*chosen;firstItem=1;
        if(end-start==4) {
          auto spelling=colorKeyword(tokens[start+2].text);
          if(!spelling||colorKeyword(tokens[start+3].text)!="hue"||
             !interpolation_detail::hueIndex(space))return {};
          auto mode=hueMethod(*spelling);
          if(!mode)return {};
          method=*mode;
        }
      }
      if(args.size()==firstItem||args.size()-firstItem>64)return {};

      auto weightOf=[&](Range token)->std::optional<double> {
        auto channel=color_function_detail::channel(span(token),refs);
        if(!channel||channel->kind!=color_function_detail::ChannelKind::Percentage)return {};
        double percentage=channel->value;
        // CSS Values range checking clamps a computed math result; a
        // literal percentage outside the declared range remains invalid.
        if(tokens[token.first].kind==K::Identifier) {
          if(std::isnan(percentage))percentage=0.;
          percentage=std::clamp(percentage,0.,100.);
        } else if(!std::isfinite(percentage)||percentage<0.||percentage>100.)return {};
        return percentage/100.;
      };
      ColorExpression mix;mix.space=space;mix.hue=method;mix.children.reserve(args.size()-firstItem);
      for(std::size_t n=firstItem;n<args.size();++n) {
        const auto [startItem,endItem]=args[n];
        // An item has a color and optionally a single percentage, in
        // either order. Treat a balanced function as one component.
        std::vector<Range> parts;
        for(std::size_t i=startItem;i<endItem;) {
          auto next=i+1;
          if(tokens[i].kind==K::Identifier&&next<endItem&&tokens[next].kind==K::OpenParen&&
             tokens[i].range.end.offset==tokens[next].range.begin.offset) {
            auto nestedClose=light_dark_detail::closing(tokens,next,endItem);
            if(!nestedClose)return {};
            next=*nestedClose+1;
          }
          parts.emplace_back(i,next);i=next;
        }
        if(parts.empty()||parts.size()>2)return {};
        std::optional<double> weight;
        Range colorRange=parts[0];
        if(parts.size()==2) {
          auto leading=weightOf(parts[0]),trailing=weightOf(parts[1]);
          if(bool(leading)==bool(trailing))return {};
          weight=leading?leading:trailing;
          if(leading)colorRange=parts[1];
        }
        auto operand=expression(span(colorRange),refs,dark,depth+1);
        if(!operand)return {};
        operand->weight=weight;
        mix.children.push_back(std::move(*operand));
      }
      return mix;
    }
  }

  inline std::optional<ColorExpression> parseColorExpressionTree(std::string_view source,
      const LengthContext& refs={},bool dark=false) {
    return color_expression_detail::expression(source,refs,dark,0);
  }

  inline std::optional<ColorOperand> parseColorExpression(std::string_view source,
      const LengthContext& refs={},bool dark=false) {
    auto tree=parseColorExpressionTree(source,refs,dark);
    if(!tree)return {};
    if(tree->operand)return std::move(tree->operand);
    if(auto value=evaluateColorExpression(*tree,{}))return std::move(*value);
    return {};
  }
}
