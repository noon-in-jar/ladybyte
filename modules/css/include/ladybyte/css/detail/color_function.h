#pragma once
#include <ladybyte/css/detail/color.h>
#include <ladybyte/css/detail/color_value.h>
#include <ladybyte/css/detail/color_conversion.h>
#include <ladybyte/css/detail/color_gamut.h>
#include <ladybyte/css/detail/math.h>
#include <array>

namespace ladybyte::css::detail {
  namespace color_function_detail {
    enum class ChannelKind { Number, Percentage, Angle, Missing };
    struct Channel {ChannelKind kind;double value{};};

    inline std::optional<Channel> channel(std::string_view source,const LengthContext& context,
        std::span<const std::pair<std::string_view,double>> numbers={}) {
      if(auto token=singleColorToken(source)) {
        auto spelling=token->text;
        if(token->kind==TokenKind::Identifier&&colorKeyword(spelling)=="none")
          return Channel{ChannelKind::Missing};
        if(token->kind==TokenKind::Dimension) {
          if(auto angle=angleRadians(spelling))return Channel{ChannelKind::Angle,*angle};
          return {};
        }
        if(token->kind!=TokenKind::Number&&token->kind!=TokenKind::Percentage)return {};
        bool percentage=token->kind==TokenKind::Percentage;
        if(percentage)spelling.remove_suffix(1);
        if(spelling.starts_with('+'))spelling.remove_prefix(1);
        double value{};
        if(!number(spelling,value))return {};
        return Channel{percentage?ChannelKind::Percentage:ChannelKind::Number,value};
      }
      auto math=evaluateMath(source,context,false,{}, {.independentPercentages=true,.preserveInfinity=true,.numbers=numbers});
      if(!math||!math->expression.instructions.empty())return {};
      switch(math->kind) {
        case MathKind::Number:return Channel{ChannelKind::Number,math->value};
        case MathKind::Percentage:return Channel{ChannelKind::Percentage,math->value};
        case MathKind::Angle:return Channel{ChannelKind::Angle,math->value};
        default:return {};
      }
    }

    inline std::optional<FunctionalColorSpace> predefinedSpace(std::string_view name) {
      using Space=FunctionalColorSpace;
      constexpr std::pair<std::string_view,Space> spaces[]{
        {"srgb",Space::Srgb},{"srgb-linear",Space::SrgbLinear},
        {"display-p3",Space::DisplayP3},{"display-p3-linear",Space::DisplayP3Linear},
        {"a98-rgb",Space::A98Rgb},{"prophoto-rgb",Space::ProPhotoRgb},
        {"rec2020",Space::Rec2020},{"xyz",Space::XyzD65},
        {"xyz-d50",Space::XyzD50},{"xyz-d65",Space::XyzD65}
      };
      for(auto [keyword,space]:spaces)if(name==keyword)return space;
      return {};
    }

    inline double hueDegrees(Channel hue) {
      if(!std::isfinite(hue.value))return 0.;
      if(hue.kind==ChannelKind::Angle) {
        // Reduce huge angles in radians before multiplying by 180/pi.
        hue.value=std::fmod(hue.value,2*std::numbers::pi_v<double>)*180/std::numbers::pi_v<double>;
      }
      double result=std::fmod(hue.value,360.);
      if(result<0)result+=360.;
      return result==360?0.:result;
    }
  }

  /// Parse exactly one absolute CSS functional color notation.
  /// Component separation is based on CSS tokens, not text splitting.
  inline std::optional<FunctionalColor> parseColorFunction(std::string_view source,const LengthContext& context={}) {
    using K=TokenKind;using C=color_function_detail::ChannelKind;
    using color_function_detail::Channel;
    if(source.size()>65536)return {};
    auto lexed=lex(source);
    if(!lexed||lexed->size()>4096)return {};
    std::vector<Token> tokens;
    for(const auto& token:*lexed)
      if(token.kind!=K::Whitespace&&token.kind!=K::Comment)tokens.push_back(token);
    if(tokens.size()<4||tokens[0].kind!=K::Identifier||tokens[1].kind!=K::OpenParen||
       tokens[0].range.end.offset!=tokens[1].range.begin.offset)return {};
    auto name=colorKeyword(tokens[0].text);
    if(!name)return {};
    const bool rgb=*name=="rgb"||*name=="rgba";
    const bool hwb=*name=="hwb";
    const bool lab=*name=="lab",lch=*name=="lch",oklab=*name=="oklab",oklch=*name=="oklch";
    const bool perceptual=lab||lch||oklab||oklch;
    const bool polar=lch||oklch,ok=oklab||oklch;
    const bool explicitColor=*name=="color",deviceCmyk=*name=="device-cmyk";
    if(!rgb&&!hwb&&!perceptual&&!explicitColor&&!deviceCmyk&&*name!="hsl"&&*name!="hsla")return {};
    using Space=FunctionalColorSpace;
    Space space=rgb?Space::Srgb:hwb?Space::Hwb:lab?Space::Lab:lch?Space::Lch:
      oklab?Space::Oklab:oklch?Space::Oklch:Space::Hsl;

    size_t i=2;
    if(explicitColor) {
      if(i>=tokens.size()||tokens[i].kind!=K::Identifier)return {};
      auto keyword=colorKeyword(tokens[i++].text);
      if(!keyword)return {};
      auto predefined=color_function_detail::predefinedSpace(*keyword);
      if(!predefined)return {};
      space=*predefined;
    }
    auto read=[&]()->std::optional<Channel> {
      if(i>=tokens.size())return {};
      const auto begin=tokens[i].range.begin.offset;
      auto end=tokens[i].range.end.offset;
      // Preserve nested calc/min/max etc. as one component.
      if(tokens[i].kind==K::Identifier&&i+1<tokens.size()&&tokens[i+1].kind==K::OpenParen&&
         end==tokens[i+1].range.begin.offset) {
        if(!mathFunction(tokens[i].text))return {};
        ++i;unsigned depth=0;
        do {
          if(i>=tokens.size()||tokens[i].kind==K::End)return {};
          if(tokens[i].kind==K::OpenParen)++depth;
          else if(tokens[i].kind==K::CloseParen)--depth;
          end=tokens[i++].range.end.offset;
        } while(depth);
      } else {
        const auto kind=tokens[i++].kind;
        if(kind!=K::Identifier&&kind!=K::Number&&kind!=K::Percentage&&kind!=K::Dimension)return {};
      }
      return color_function_detail::channel(source.substr(begin,end-begin),context);
    };
    auto take=[&](K kind) {
      if(i<tokens.size()&&tokens[i].kind==kind){++i;return true;}return false;
    };
    auto first=read();if(!first)return {};
    const bool legacy=take(K::Comma);
    if((hwb||perceptual||explicitColor)&&legacy)return {};
    auto second=read();if(!second||(legacy&&!take(K::Comma)))return {};
    auto third=read();if(!third)return {};
    // CSS Color 5 non-calibrated device-cmyk display projection.
    // The comma-separated form is exactly four numbers; modern syntax
    // permits numbers, percentages, missing components and slash alpha.
    if(deviceCmyk) {
      if(legacy&&!take(K::Comma))return {};
      auto fourth=read();if(!fourth)return {};
      const std::array<Channel,4> ink{*first,*second,*third,*fourth};
      std::array<double,4> cmyk{};
      for(std::size_t n=0;n<4;++n) {
        const auto value=ink[n];
        if(value.kind==C::Angle||(legacy&&value.kind!=C::Number))return {};
        cmyk[n]=value.kind==C::Missing?0.:
          std::clamp(value.value/(value.kind==C::Percentage?100.:1.),0.,1.);
      }
      FunctionalColor result{Space::Srgb,{},1.,false,true};
      if(!legacy&&i<tokens.size()&&tokens[i].kind==K::Delimiter&&tokens[i].text=="/") {
        ++i;auto alpha=read();if(!alpha||alpha->kind==C::Angle)return {};
        if(alpha->kind==C::Missing)result.alpha.reset();
        else result.alpha=std::clamp(alpha->value/(alpha->kind==C::Percentage?100.:1.),0.,1.);
      }
      if(!take(K::CloseParen)||!take(K::End)||i!=tokens.size())return {};
      // Without a usable ICC profile, the specification supplies this
      // approximate sRGB conversion, independent of the output printer.
      for(std::size_t n=0;n<3;++n)
        result.channels[n]=(1.-cmyk[n])*(1.-cmyk[3]);
      return result;
    }
    std::array<Channel,3> values{*first,*second,*third};
    FunctionalColor result{space,{},1.,legacy,explicitColor};
    bool hasAlpha=legacy?take(K::Comma):
      i<tokens.size()&&tokens[i].kind==K::Delimiter&&tokens[i].text=="/";
    if(hasAlpha) {
      if(!legacy)++i;
      auto alpha=read();if(!alpha||alpha->kind==C::Angle||(legacy&&alpha->kind==C::Missing))return {};
      if(alpha->kind==C::Missing)result.alpha.reset();
      else result.alpha=std::clamp(alpha->value/(alpha->kind==C::Percentage?100.:1.),0.,1.);
    }
    if(!take(K::CloseParen)||!take(K::End)||i!=tokens.size())return {};
    if(legacy) {
      for(auto value:values)if(value.kind==C::Missing)return {};
      if(rgb&&(first->kind!=second->kind||first->kind!=third->kind))return {};
      if(!rgb&&(second->kind!=C::Percentage||third->kind!=C::Percentage))return {};
    }
    for(size_t n=0;n<3;++n) {
      const auto value=values[n];
      if(value.kind==C::Missing)continue;
      if(explicitColor) {
        if(value.kind==C::Angle)return {};
        // Explicit color coordinates outside the reference range remain
        // valid and must survive until actual-value gamut mapping.
        result.channels[n]=value.value/(value.kind==C::Percentage?100.:1.);
      } else if(perceptual) {
        if(polar&&n==2) {
          if(value.kind==C::Percentage)return {};
          result.channels[n]=color_function_detail::hueDegrees(value);
          continue;
        }
        if(value.kind==C::Angle)return {};
        double coordinate=value.value;
        if(value.kind==C::Percentage) {
          // Percentages are relative to each coordinate's CSS reference range.
          const double scale=n==0?(ok?1.:100.):ok?.4:polar?150.:125.;
          coordinate=(coordinate/100.)*scale;
        }
        if(n==0)coordinate=std::clamp(coordinate,0.,ok?1.:100.);
        else if(polar)coordinate=std::max(0.,coordinate);
        result.channels[n]=coordinate;
      } else if(rgb) {
        if(value.kind==C::Angle)return {};
        result.channels[n]=std::clamp(value.value/(value.kind==C::Percentage?100.:255.),0.,1.);
      } else if(n==0) {
        if(value.kind==C::Percentage)return {};
        result.channels[n]=color_function_detail::hueDegrees(value);
      } else {
        if(value.kind==C::Angle)return {};
        // Negative HSL saturation clamps to zero; HWB W/B and other
        // out-of-range values are retained until conversion/gamut mapping.
        result.channels[n]=!hwb&&n==1?std::max(0.,value.value/100.):value.value/100.;
      }
    }
    return result;
  }

  // Encoded sRGB coordinates before byte quantization (possibly out of gamut).
  inline std::array<double,3> floatingSrgb(const FunctionalColor& color) {
    std::array<double,3> rgb{};
    for(size_t i=0;i<3;++i)rgb[i]=color.channels[i].value_or(0.);
    using Space=FunctionalColorSpace;
    using namespace color_conversion;
    switch(color.space) {
      case Space::SrgbLinear:return linearToEncodedSrgb(rgb);
      case Space::DisplayP3:return rgbToEncodedSrgb(rgb,linearP3ToXyzD65,decodeSrgb);
      case Space::DisplayP3Linear:return rgbToEncodedSrgb(rgb,linearP3ToXyzD65);
      case Space::A98Rgb:return rgbToEncodedSrgb(rgb,linearA98ToXyzD65,decodeA98);
      case Space::ProPhotoRgb:return rgbToEncodedSrgb(rgb,linearProPhotoToXyzD50,decodeProPhoto,true);
      case Space::Rec2020:return rgbToEncodedSrgb(rgb,linearRec2020ToXyzD65,decodeRec2020);
      case Space::XyzD50:return xyzToEncodedSrgb(transform(bradfordD50ToD65,safeCoordinates(rgb)));
      case Space::XyzD65:return xyzToEncodedSrgb(safeCoordinates(rgb));
      default:break;
    }
    if(color.space==Space::Lab||color.space==Space::Lch) {
      if(color.space==Space::Lch)rgb=polarToCartesian(rgb);
      return xyzToEncodedSrgb(transform(bradfordD50ToD65,labToXyzD50(rgb)));
    }
    if(color.space==Space::Oklab||color.space==Space::Oklch) {
      if(color.space==Space::Oklch)rgb=polarToCartesian(rgb);
      return xyzToEncodedSrgb(oklabToXyzD65(rgb));
    }
    if(color.space==FunctionalColorSpace::Hsl||color.space==FunctionalColorSpace::Hwb) {
      const bool hwb=color.space==FunctionalColorSpace::Hwb;
      const double h=rgb[0],s=hwb?1.:std::min(rgb[1],1e98),
        l=hwb?.5:std::clamp(rgb[2],-1e98,1e98);
      const double white=rgb[1],black=rgb[2];
      if(l==0.)rgb.fill(0.);
      else if(l==1.)rgb.fill(1.);
      else {
        const double segment=h/60.;
        // Equivalent to the CSS HSL conversion on every finite L,
        // including L outside [0,1] and tiny values near black.
        const double chroma=2.*std::min(l,1.-l)*s;
        const double secondary=1.-std::abs(std::fmod(segment,2.)-1.);
        const auto sector=static_cast<int>(segment)%6;
        constexpr double low=0.,high=1.;
        const std::array<std::array<double,3>,6> factors{{
          {high,secondary,low},{secondary,high,low},{low,high,secondary},
          {low,secondary,high},{secondary,low,high},{high,low,secondary}
        }};
        // Equivalent chroma conversion without subtracting two infinities.
        for(size_t k=0;k<3;++k) {
          const double factor=factors[sector][k]-.5;
          rgb[k]=factor==0?l:l+chroma*factor;
        }
      }
      if(hwb) {
        // CSS Color 4 §8: whiteness and blackness are not individually
        // clamped. When their sum reaches one, the hue is powerless.
        const double sum=white+black;
        if(sum>=1.) {
          double gray;
          if(std::isinf(white)||std::isinf(black)) {
            // Deterministic limits for unbounded calculated channels.
            gray=std::isinf(white)?(std::isinf(black)?.5:1.):0.;
          } else if(std::isfinite(sum)) {
            gray=white/sum;
          } else {
            // Scale before division to avoid overflowing a finite sum.
            const double scale=std::max(std::abs(white),std::abs(black));
            gray=(white/scale)/(white/scale+black/scale);
          }
          rgb.fill(gray);
        } else {
          // Interpolate between white and the remaining lightness.
          // Keeping endpoints exact avoids accidental quantization drift.
          for(auto& c:rgb)c=std::lerp(white,1.-black,c);
        }
      }
    }
    return rgb;
  }

  inline SrgbColor projectSrgb(const FunctionalColor& color) {
    auto byte=[](double value) {
      if(std::isnan(value))value=0;
      return static_cast<std::uint8_t>(std::lround(255*std::clamp(value,0.,1.)));
    };
    using Space=FunctionalColorSpace;
    const bool cie=color.space==Space::Lab||color.space==Space::Lch;
    const bool ok=color.space==Space::Oklab||color.space==Space::Oklch;
    // At the lightness endpoints CSS specifies display black/white even
    // when the authored chromatic coordinates are out of gamut. Do not
    // erase those coordinates in the typed color or floating conversion.
    if(cie||ok) {
      const auto lightness=color.channels[0].value_or(0.);
      const auto alpha=byte(color.alpha.value_or(0.));
      if(lightness<=0)return {0,0,0,alpha};
      if(lightness>=(cie?100.:1.))return {255,255,255,alpha};
    }
    std::optional<color_conversion::Triple> authoredOklab;
    if(ok) {
      color_conversion::Triple coordinates{};
      for(size_t n=0;n<3;++n)coordinates[n]=color.channels[n].value_or(0.);
      if(color.space==Space::Oklch)coordinates=color_conversion::polarToCartesian(coordinates);
      authoredOklab=coordinates;
    }
    const auto rgb=color_conversion::gamutMapSrgb(floatingSrgb(color),authoredOklab);
    // Map only at the native paint boundary. Authored coordinates, alpha
    // and missing components remain available in the typed representation.
    return {byte(rgb[0]),byte(rgb[1]),byte(rgb[2]),byte(color.alpha.value_or(0.))};
  }
  inline std::optional<FunctionalColor> parseAbsoluteColor(std::string_view source,const LengthContext& context={}) {
    if(auto literal=parseSrgbLiteral(source))return srgbColorValue(literal->red,literal->green,literal->blue,literal->alpha);
    return parseColorFunction(source,context);
  }
  inline std::optional<SrgbColor> parseSrgbColor(std::string_view source,const LengthContext& context={}) {
    if(auto literal=parseSrgbLiteral(source))return literal;
    if(auto function=parseColorFunction(source,context))return projectSrgb(*function);
    return {};
  }
}
