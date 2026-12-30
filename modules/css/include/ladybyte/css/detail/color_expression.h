#pragma once
#include <ladybyte/css/detail/color_interpolation.h>
#include <ladybyte/css/detail/color_operand.h>
#include <ladybyte/css/detail/light_dark.h>

namespace ladybyte::css::detail {
  // A chosen light-dark() branch, literal or semantic operand, or an
  // ordered weighted mix. Keep the tree until its actual contextual
  // operands are known; never substitute an arbitrary byte color.
  struct ColorExpression {
    std::optional<ColorOperand> operand;
    FunctionalColorSpace space{FunctionalColorSpace::Oklab};
    HueInterpolation hue{HueInterpolation::Shorter};
    std::vector<ColorExpression> children;
    std::optional<double> weight; // a child's normalized-input fraction
    bool operator==(const ColorExpression&) const = default;
  };

  inline std::optional<FunctionalColor> evaluateColorExpression(const ColorExpression& expression,
                                                                 const ColorLookup& lookup) {
    if(expression.operand)return resolveColorOperand(*expression.operand,lookup);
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
      if(name!="light-dark"&&name!="color-mix")return {};
      auto close=light_dark_detail::closing(tokens,1,tokens.size());
      if(!close||*close+1!=tokens.size())return {};
      auto span=[&](Range range){return light_dark_detail::span(source,tokens,range.first,range.second);};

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
