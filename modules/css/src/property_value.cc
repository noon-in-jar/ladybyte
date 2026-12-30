#include <ladybyte/css/detail/property_value.h>
#include <ladybyte/css/detail/property_dependencies.h>
#include <ladybyte/css/detail/math.h>
#include <ladybyte/css/detail/color_expression.h>
#include <ladybyte/css/variables.h>

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace ladybyte::css::detail {
  namespace {
    using K=TokenKind;using T=PropertySyntaxType;using M=PropertyMultiplier;
    bool trivia(K k){return k==K::Comment||k==K::Whitespace;}
    std::string lower(std::string value) {
      for(auto& c:value)if(c>='A'&&c<='Z')c+='a'-'A';
      return value;
    }
    bool reserved(std::string_view name) {
      const auto word=lower(std::string(name));
      return word=="initial"||word=="inherit"||word=="unset"||word=="revert"||word=="revert-layer"||word=="default";
    }
    std::string numeric(double v) {
      std::ostringstream stream;stream.imbue(std::locale::classic());
      stream<<std::setprecision(std::numeric_limits<double>::max_digits10)<<(v==0?0.:v);
      return stream.str();
    }
    std::string_view trimmed(std::string_view v) {
      const auto first=v.find_first_not_of(" \t\r\n\f");
      if(first==v.npos)return {};
      return v.substr(first,v.find_last_not_of(" \t\r\n\f")-first+1);
    }
    std::optional<Token> one(std::string_view source) {
      auto tokens=lex(source);if(!tokens)return {};
      std::optional<Token> result;
      for(const auto& token:*tokens) {
        if(trivia(token.kind)||token.kind==K::End)continue;
        if(result)return {};
        result=token;
      }
      return result;
    }
    // A view into the original balanced token stream for each top-level
    // item; whitespace inside a function never splits the list.
    std::optional<std::vector<std::string_view>> values(std::string_view source,M multiplier) {
      if(multiplier==M::Single)return std::vector<std::string_view>{source};
      auto parsed=lex(source);if(!parsed)return {};
      std::vector<std::string_view> out;
      std::vector<K> closers;
      const auto& tokens=*parsed;
      if(multiplier==M::SpaceList) {
        // CSS component values need not have textual whitespace between
        // them: 1px+2px and consecutive functions are distinct tokens.
        for(size_t i=0;i<tokens.size()&&tokens[i].kind!=K::End;) {
          if(trivia(tokens[i].kind)){++i;continue;}
          if(tokens[i].kind==K::Comma||out.size()>=4096)return {};
          const auto start=static_cast<size_t>(tokens[i].text.data()-source.data());
          auto end=i+1;
          if(tokens[i].kind==K::Identifier&&tokens[end].kind==K::OpenParen) {
            closers.push_back(K::CloseParen);++end;
            while(end<tokens.size()&&!closers.empty()) {
              auto k=tokens[end++].kind;
              if(k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace)
                closers.push_back(k==K::OpenParen?K::CloseParen:k==K::OpenBracket?K::CloseBracket:K::CloseBrace);
              else if(k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace) {
                if(closers.back()!=k)return {};
                closers.pop_back();
              } else if(k==K::End)return {};
              if(closers.size()>128)return {};
            }
            if(!closers.empty())return {};
          }
          const auto finish=static_cast<size_t>(tokens[end-1].text.data()-source.data())+tokens[end-1].text.size();
          out.push_back(source.substr(start,finish-start));i=end;
        }
        if(out.empty())return {};
        return out;
      }
      size_t first=0,last=0;
      bool started=false;
      auto emit=[&] {
        if(!started||out.size()>=4096)return false;
        out.push_back(source.substr(first,last-first));
        started=false;return true;
      };
      for(const auto& token:tokens) {
        const auto k=token.kind;
        if(k==K::End)break;
        if(closers.empty()&&(k==K::Comma||trivia(k))) {
          if(k==K::Comma) {
            if(multiplier!=M::CommaList||!emit())return {};
          } else if(multiplier==M::SpaceList&&started) {
            if(!emit())return {};
          }
          continue;
        }
        if(k==K::OpenParen||k==K::OpenBracket||k==K::OpenBrace) {
          closers.push_back(k==K::OpenParen?K::CloseParen:k==K::OpenBracket?K::CloseBracket:K::CloseBrace);
          if(closers.size()>128)return {};
        } else if(k==K::CloseParen||k==K::CloseBracket||k==K::CloseBrace) {
          if(closers.empty()||closers.back()!=k)return {};
          closers.pop_back();
        }
        const auto offset=static_cast<size_t>(token.text.data()-source.data());
        if(!started){first=offset;started=true;}
        last=offset+token.text.size();
      }
      if(!closers.empty())return {};
      if(started){if(!emit())return {};}
      else if(multiplier==M::CommaList)return {}; // trailing comma
      if(out.empty())return {};
      return out;
    }
    struct Dimension {double value{};std::string unit;};
    std::optional<Dimension> dimension(const Token& token) {
      if(token.kind!=K::Dimension)return {};
      auto text=token.text;
      if(text.starts_with('+'))text.remove_prefix(1);
      const auto digit=[](char c){return c>='0'&&c<='9';};
      size_t i=text.starts_with('-')?1:0;
      while(i<text.size()&&digit(text[i]))++i;
      if(i+1<text.size()&&text[i]=='.'&&digit(text[i+1])) {
        ++i;while(i<text.size()&&digit(text[i]))++i;
      }
      if(i<text.size()&&(text[i]=='e'||text[i]=='E')) {
        auto j=i+1;if(j<text.size()&&(text[j]=='+'||text[j]=='-'))++j;
        if(j<text.size()&&digit(text[j])){i=j;while(i<text.size()&&digit(text[i]))++i;}
      }
      auto unit=identifierName(text.substr(i));double n{};
      if(!unit||!number(text.substr(0,i),n))return {};
      return Dimension{n,lower(*unit)};
    }
    bool independent(std::string_view source) {
      if(hasSubstitution(source))return false;
      const auto units=propertyUnitDependencies(source);
      return !units.elementFont&&!units.rootFont&&!units.elementMetrics&&!units.rootMetrics&&
        !units.elementLine&&!units.rootLine&&!units.container;
    }
    std::optional<std::string> retainedLength(std::string_view source,const LengthContext& context) {
      auto tokens=lex(source);if(!tokens)return {};
      std::string result;
      for(const auto& token:*tokens) {
        if(token.kind==K::Dimension) {
          if(auto length=parseLength(token.text)) {
            auto pixels=resolveLengthDouble(*length,context);if(!pixels)return {};
            result+=numeric(*pixels)+"px";continue;
          }
        }
        if(token.kind==K::Comment)result+=' ';
        else result+=token.text;
      }
      return result;
    }
    // Preserve computed precision, space and missingness through var().
    // In particular, do not quantize to the native byte-paint projection.
    std::string_view spaceName(FunctionalColorSpace space) {
      using S=FunctionalColorSpace;
      switch(space) {
        case S::Srgb:return "srgb";case S::SrgbLinear:return "srgb-linear";
        case S::Hsl:return "hsl";case S::Hwb:return "hwb";case S::Lab:return "lab";
        case S::Lch:return "lch";case S::Oklab:return "oklab";case S::Oklch:return "oklch";
        case S::DisplayP3:return "display-p3";case S::DisplayP3Linear:return "display-p3-linear";
        case S::A98Rgb:return "a98-rgb";case S::ProPhotoRgb:return "prophoto-rgb";
        case S::Rec2020:return "rec2020";case S::XyzD50:return "xyz-d50";case S::XyzD65:return "xyz-d65";
      }
      return "";
    }
    bool namedColorFunction(FunctionalColorSpace s) {
      using S=FunctionalColorSpace;
      return s==S::Hsl||s==S::Hwb||s==S::Lab||s==S::Lch||s==S::Oklab||s==S::Oklch;
    }
    std::optional<std::string> serializedColor(const FunctionalColor& color) {
      using S=FunctionalColorSpace;
      auto name=spaceName(color.space);
      if(name.empty())return {};
      auto component=[](const std::optional<double>& x,double scale,std::string_view unit)->std::optional<std::string> {
        if(!x)return "none";
        double v=*x*scale;
        if(!std::isfinite(v))return {};
        return numeric(v)+std::string(unit);
      };
      // rgb()/hsl() can preserve their original form, but extended srgb
      // coordinates must be serialized as color(srgb ...), not clamped.
      const bool rgb=color.space==S::Srgb&&!color.explicitColor;
      const bool polarRgb=color.space==S::Hsl||color.space==S::Hwb;
      std::string result=rgb?"rgb(":namedColorFunction(color.space)?std::string(name)+"(":"color("+std::string(name)+" ";
      for(std::size_t n=0;n<3;++n) {
        if(n)result+=' ';
        const bool percentage=polarRgb&&n>0;
        auto text=component(color.channels[n],rgb?255.:percentage?100.:1.,percentage?"%":"");
        if(!text)return {};
        result+=*text;
      }
      auto alpha=component(color.alpha,1.,"");if(!alpha)return {};
      return result+" / "+*alpha+")";
    }
    // Serialize unresolved currentColor-dependent expressions after
    // freezing all other contextual coordinates at their origin. A
    // descendant can change its foreground, but not the original system
    // palette, light/dark branch, font metric or computed mix weight.
    std::optional<std::string> serializedColorExpression(const ColorExpression& expression,const ColorLookup& lookup,
        unsigned depth=0) {
      if(depth>32)return {};
      if(auto color=evaluateColorExpression(expression,lookup))return serializedColor(*color);
      if(expression.operand) {
        if(std::holds_alternative<CurrentColorOperand>(*expression.operand))return "currentcolor";
        return {}; // a system role without an actual host color is invalid here
      }
      if(expression.contrast||expression.relative) {
        if(expression.children.size()!=1)return {};
        auto child=serializedColorExpression(expression.children.front(),lookup,depth+1);
        if(!child)return {};
        if(expression.contrast)return "contrast-color("+*child+")";
        const auto& relative=*expression.relative;
        const auto name=spaceName(relative.space);
        const bool extended=!relative.rgb&&!relative.alphaOnly&&!namedColorFunction(relative.space);
        std::string result=relative.alphaOnly?"alpha(from ":relative.rgb?"rgb(from ":
          extended?"color(from ":std::string(name)+"(from ";
        result+=*child;
        if(extended)result+=" "+std::string(name);
        if(!relative.alphaOnly)for(const auto& channel:relative.channels) {
          auto frozen=retainedLength(channel,relative.references);if(!frozen)return {};
          result+=" "+*frozen;
        }
        if(relative.alpha) {
          auto frozen=retainedLength(*relative.alpha,relative.references);if(!frozen)return {};
          result+=" / "+*frozen;
        }
        return result+")";
      }
      std::string result="color-mix(in "+std::string(spaceName(expression.space));
      if(interpolation_detail::hueIndex(expression.space)) {
        auto hue=expression.hue==HueInterpolation::Shorter?"shorter":expression.hue==HueInterpolation::Longer?"longer":
          expression.hue==HueInterpolation::Increasing?"increasing":"decreasing";
        result+=" "+std::string(hue)+" hue";
      }
      for(const auto& child:expression.children) {
        auto resolved=serializedColorExpression(child,lookup,depth+1);if(!resolved)return {};
        result+=", "+*resolved;
        if(child.weight)result+=" "+numeric(*child.weight*100.)+"%";
      }
      return result+")";
    }
    std::optional<std::string> registeredColor(std::string_view source,const LengthContext& context,
        const RegisteredColorContext& color) {
      bool dark=false;
      if(hasLightDark(source)&&color.darkScheme) {
        auto chosen=color.darkScheme();if(!chosen)return {};
        dark=*chosen;
      }
      auto tree=parseColorExpressionTree(source,context,dark);
      if(!tree)return {};
      // Validation may use a dummy palette solely to check grammar.
      // No validation value is used as the actual computed registration.
      ColorLookup lookup;
      lookup.system=color.system;
      if(color.validation&&!lookup.system)lookup.system=[](SystemColor){return std::optional(srgbColorValue(0,0,0));};
      freezeSystemOperands(*tree,lookup);
      // Do not supply currentColor to the lookup: it remains a symbolic
      // computed color and resolves at the element consuming var().
      return serializedColorExpression(*tree,{});
    }
    std::optional<std::string> scalar(const PropertySyntaxComponent& type,std::string_view source,const LengthContext& context,const RegisteredColorContext& color) {
      source=trimmed(source);
      if(source.empty())return {};
      auto simple=one(source);
      const auto kind=type.type;
      if(kind==T::Color)return registeredColor(source,context,color);
      if(kind==T::Literal||kind==T::CustomIdent) {
        if(!simple||simple->kind!=K::Identifier)return {};
        auto decoded=identifierName(simple->text);
        if(!decoded||reserved(*decoded)||(kind==T::Literal&&*decoded!=type.literal))return {};
        return std::string(simple->text);
      }
      if(kind==T::String) {
        if(!simple||simple->kind!=K::String||!stringValue(simple->text))return {};
        return std::string(simple->text);
      }
      if(kind!=T::Length&&kind!=T::LengthPercentage&&kind!=T::Percentage&&
         kind!=T::Angle&&kind!=T::Number&&kind!=T::Integer&&kind!=T::Time&&kind!=T::Resolution)return {};
      // Unitless literal zero is a length; calc(0) is still a number.
      if((kind==T::Length||kind==T::LengthPercentage)&&simple&&simple->kind==K::Number) {
        auto text=simple->text;if(text.starts_with('+'))text.remove_prefix(1);
        double n{};if(number(text,n)&&n==0)return "0px";
      }
      auto refs=context;refs.percentage.reset();
      std::optional<MathValue> computed;
      if(simple) {
        if(simple->kind==K::Number) {
          auto text=simple->text;if(text.starts_with('+'))text.remove_prefix(1);
          double n{};if(number(text,n))computed=MathValue{MathKind::Number,n};
        } else if(simple->kind==K::Dimension||simple->kind==K::Percentage) {
          if(auto angle=angleRadians(simple->text))computed=MathValue{MathKind::Angle,*angle};
          else if(auto value=timeOrResolution(simple->text))computed=*value;
          else if(auto length=parseLength(simple->text)) {
            if(length->unit==LengthUnit::Percent)computed=MathValue{MathKind::Percentage,length->value};
            else if(auto pixels=resolveLengthDouble(*length,refs))computed=MathValue{MathKind::Length,*pixels};
          }
        }
      } else {
        // Registered percentages are independent of any consuming property.
        // First try pure numeric type algebra (including percentage ratios).
        // Only a length-percentage syntax permits deferred mixed dimensions.
        computed=evaluateMath(source,refs,false,{}, {.independentPercentages=true,.preserveInfinity=true});
        if(!computed&&kind==T::LengthPercentage)
          computed=evaluateMath(source,refs,true,{}, {.preserveInfinity=true});
      }
      if(!computed)return {};
      using MK=MathKind;
      const auto finite=[](double n,double limit) {
        if(std::isnan(n))return 0.;
        return std::clamp(n,-limit,limit);
      };
      // The spec allows implementation-specific finite ranges. Keep
      // registered computed values separate from the tighter, safe native
      // layout and typography ranges applied by their eventual consumer.
      const double n=computed->value;
      const auto numberLimit=std::numeric_limits<double>::max();
      const auto floatLimit=double(std::numeric_limits<float>::max());
      if(kind==T::Time)return computed->kind==MK::Time?std::optional(numeric(finite(n,numberLimit))+"s"):std::nullopt;
      if(kind==T::Resolution) {
        if(computed->kind!=MK::Resolution||(simple&&n<0))return {};
        return numeric(std::max(0.,finite(n,numberLimit)))+"dppx";
      }
      if(kind==T::Length||kind==T::LengthPercentage) {
        if(computed->kind==MK::Length) {
          if(!computed->expression.instructions.empty())return retainedLength(source,refs);
          return numeric(std::isfinite(n)?n:finite(n,33554431.))+"px";
        }
        if(kind==T::LengthPercentage&&computed->kind==MK::Percentage)return numeric(finite(n,floatLimit))+"%";
        return {};
      }
      if(kind==T::Percentage)return computed->kind==MK::Percentage?std::optional(numeric(finite(n,floatLimit))+"%"):std::nullopt;
      if(kind==T::Angle)return computed->kind==MK::Angle?std::optional(numeric(finite(n*180./std::numbers::pi_v<double>,floatLimit))+"deg"):std::nullopt;
      if(computed->kind!=MK::Number)return {};
      if(kind==T::Integer) {
        if(simple&&(simple->kind!=K::Number||simple->text.find_first_of(".eE")!=std::string_view::npos))return {};
        std::ostringstream stream;stream.imbue(std::locale::classic());
        const auto rounded=std::floor(finite(n,numberLimit)+.5);
        stream<<std::fixed<<std::setprecision(0)<<(rounded==0?0.:rounded);
        return stream.str();
      }
      return numeric(finite(n,numberLimit));
    }
  }

  PropertyUnitDependencies propertyUnitDependencies(std::string_view source) {
    PropertyUnitDependencies result;
    auto tokens=lex(source);if(!tokens)return result;
    for(const auto& token:*tokens)if(token.kind==K::Dimension) {
      auto parsed=dimension(token);if(!parsed)continue;
      const auto& unit=parsed->unit;
      if(unit=="em")result.elementFont=true;
      else if(unit=="rem")result.rootFont=true;
      else if(unit=="ex"||unit=="ch"||unit=="cap"||unit=="ic")result.elementMetrics=true;
      else if(unit=="rex"||unit=="rch"||unit=="rcap"||unit=="ric")result.rootMetrics=true;
      else if(unit=="lh")result.elementLine=true;
      else if(unit=="rlh")result.rootLine=true;
      else if(unit=="cqw"||unit=="cqh"||unit=="cqi"||unit=="cqb"||unit=="cqmin"||unit=="cqmax")result.container=true;
    }
    return result;
  }

  std::optional<std::string> computeRegisteredPrimitive(const PropertyRegistrationCandidate& property,
      std::string_view source,bool initial,const LengthContext& context,const RegisteredColorContext& color) {
    if(source.size()>1024*1024)return {};
    if(property.syntax.universal)return lex(source)?std::optional(std::string(source)):std::nullopt;
    if(initial&&!independent(source))return {};
    for(const auto& type:property.syntax.alternatives) {
      auto items=values(source,type.multiplier);if(!items)continue;
      std::string result;bool valid=true;
      for(auto item:*items) {
        auto value=scalar(type,item,context,color);
        if(!value){valid=false;break;}
        if(!result.empty())result+=type.multiplier==M::CommaList?", ":" ";
        if(result.size()+value->size()>1024*1024){valid=false;break;}
        result+=*value;
      }
      if(valid)return result;
    }
    return {};
  }
}
