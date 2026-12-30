#pragma once
#include <ladybyte/css/detail/number.h>
#include <ladybyte/css/lexer.h>

#include <limits>
#include <algorithm>
#include <optional>

namespace ladybyte::css::detail {
  // A length retains its unit until the caller supplies the reference
  // required by the property. Missing geometry is not the same as zero.
  enum class LengthUnit {
    Px, Em, Rem, Percent,
    Vw, Vh, Vi, Vb, Vmin, Vmax,
    Svw, Svh, Svi, Svb, Svmin, Svmax,
    Lvw, Lvh, Lvi, Lvb, Lvmin, Lvmax,
    Dvw, Dvh, Dvi, Dvb, Dvmin, Dvmax,
    Ex, Cap, Ch, Ic, Rex, Rcap, Rch, Ric, Lh, Rlh
  };
  static_assert(int(LengthUnit::Svw)==int(LengthUnit::Vw)+6 &&
    int(LengthUnit::Lvw)==int(LengthUnit::Svw)+6 &&
    int(LengthUnit::Dvw)==int(LengthUnit::Lvw)+6 &&
    int(LengthUnit::Dvmax)==int(LengthUnit::Dvw)+5);
  struct Length {
    double value{};
    LengthUnit unit{LengthUnit::Px};
  };
  struct FontMetricReferences {
    std::optional<float> ex,cap,ch,ic;
    bool operator==(const FontMetricReferences&) const = default;
  };
  inline bool isFontMetric(LengthUnit unit) {return unit>=LengthUnit::Ex&&unit<=LengthUnit::Ric;}
  inline bool isRootFontMetric(LengthUnit unit) {return unit>=LengthUnit::Rex&&unit<=LengthUnit::Ric;}
  struct LengthContext {
    // Classic (unprefixed) viewport units are defined by the large viewport.
    std::optional<double> em, rem, percentage, viewportWidth, viewportHeight;
    std::optional<double> smallViewportWidth,smallViewportHeight;
    std::optional<double> dynamicViewportWidth,dynamicViewportHeight;
    FontMetricReferences fontMetrics,rootFontMetrics;
    std::optional<double> lineHeight,rootLineHeight;
    bool operator==(const LengthContext&) const = default;
  };

  inline std::optional<Length> parseLength(std::string_view input) {
    auto tokens = lex(input);
    if (!tokens) return {};
    const Token* token = nullptr;
    for (const auto& t : *tokens) {
      if (t.kind == TokenKind::Whitespace || t.kind == TokenKind::Comment || t.kind == TokenKind::End)
        continue;
      if (token) return {};
      token = &t;
    }
    if (!token) return {};
    auto value = token->text;
    if (value.starts_with('+')) value.remove_prefix(1);
    double n{};
    if (token->kind == TokenKind::Number)
      return number(value,n) && n == 0 ? std::optional(Length{}) : std::nullopt;
    if (token->kind != TokenKind::Dimension && token->kind != TokenKind::Percentage) return {};
    struct Unit {
      std::string_view suffix;
      LengthUnit unit;
      double factor;
    };
    // Absolute CSS units are defined relative to the CSS reference pixel,
    // independent of device-pixel density. Match rem before em.
    constexpr Unit units[] = {
      {"svmin",LengthUnit::Svmin,1}, {"svmax",LengthUnit::Svmax,1}, {"svw",LengthUnit::Svw,1}, {"svh",LengthUnit::Svh,1}, {"svi",LengthUnit::Svi,1}, {"svb",LengthUnit::Svb,1},
      {"lvmin",LengthUnit::Lvmin,1}, {"lvmax",LengthUnit::Lvmax,1}, {"lvw",LengthUnit::Lvw,1}, {"lvh",LengthUnit::Lvh,1}, {"lvi",LengthUnit::Lvi,1}, {"lvb",LengthUnit::Lvb,1},
      {"dvmin",LengthUnit::Dvmin,1}, {"dvmax",LengthUnit::Dvmax,1}, {"dvw",LengthUnit::Dvw,1}, {"dvh",LengthUnit::Dvh,1}, {"dvi",LengthUnit::Dvi,1}, {"dvb",LengthUnit::Dvb,1},
      {"vmin",LengthUnit::Vmin,1}, {"vmax",LengthUnit::Vmax,1},
      {"vw",LengthUnit::Vw,1}, {"vh",LengthUnit::Vh,1},
      {"vi",LengthUnit::Vi,1}, {"vb",LengthUnit::Vb,1},
      {"rlh",LengthUnit::Rlh,1},{"lh",LengthUnit::Lh,1},
      {"rex",LengthUnit::Rex,1},{"rcap",LengthUnit::Rcap,1},{"rch",LengthUnit::Rch,1},{"ric",LengthUnit::Ric,1},
      {"ex",LengthUnit::Ex,1},{"cap",LengthUnit::Cap,1},{"ch",LengthUnit::Ch,1},{"ic",LengthUnit::Ic,1},
      {"rem",LengthUnit::Rem,1}, {"em",LengthUnit::Em,1},
      {"%",LengthUnit::Percent,1}, {"px",LengthUnit::Px,1},
      {"in",LengthUnit::Px,96}, {"cm",LengthUnit::Px,96.0/2.54},
      {"mm",LengthUnit::Px,96.0/25.4}, {"q",LengthUnit::Px,96.0/101.6},
      {"pt",LengthUnit::Px,96.0/72}, {"pc",LengthUnit::Px,16}
    };
    for (const auto& unit : units) {
      if (value.size() <= unit.suffix.size()) continue;
      auto suffix = value.substr(value.size()-unit.suffix.size());
      bool matches = true;
      for (size_t i=0; i<suffix.size(); ++i) {
        char c = suffix[i];
        if (c >= 'A' && c <= 'Z') c += 'a'-'A';
        if (c != unit.suffix[i]) { matches=false; break; }
      }
      if (!matches) continue;
      if (!number(value.substr(0,value.size()-suffix.size()),n)) return {};
      n *= unit.factor;
      if (!std::isfinite(n)) return {};
      return Length{n,unit.unit};
    }
    return {};
  }

  inline std::optional<double> resolveLengthDouble(Length length, const LengthContext& context = {}) {
    double factor = 1;
    auto valid=[](std::optional<double> axis) {return axis&&std::isfinite(*axis)&&*axis>=0;};
    auto viewportFactor=[&](int axis,std::optional<double> w,std::optional<double> h)->std::optional<double> {
      // horizontal-tb (both LTR and RTL): inline width, block height.
      if(axis==0||axis==2)return valid(w)?std::optional(*w/100):std::nullopt;
      if(axis==1||axis==3)return valid(h)?std::optional(*h/100):std::nullopt;
      if(!valid(w)||!valid(h))return {};
      return (axis==4?std::min(*w,*h):std::max(*w,*h))/100;
    };
    switch (length.unit) {
      case LengthUnit::Px: break;
      case LengthUnit::Em: if (!context.em) return {}; factor=*context.em; break;
      case LengthUnit::Rem: if (!context.rem) return {}; factor=*context.rem; break;
      case LengthUnit::Percent: if (!context.percentage) return {}; factor=*context.percentage/100; break;
      case LengthUnit::Lh: if(!context.lineHeight)return {};factor=*context.lineHeight;break;
      case LengthUnit::Rlh: if(!context.rootLineHeight)return {};factor=*context.rootLineHeight;break;
      case LengthUnit::Ex: case LengthUnit::Cap: case LengthUnit::Ch: case LengthUnit::Ic:
      case LengthUnit::Rex: case LengthUnit::Rcap: case LengthUnit::Rch: case LengthUnit::Ric: {
        const auto& metrics=isRootFontMetric(length.unit)?context.rootFontMetrics:context.fontMetrics;
        const int index=int(length.unit)-int(isRootFontMetric(length.unit)?LengthUnit::Rex:LengthUnit::Ex);
        const auto metric=index==0?metrics.ex:index==1?metrics.cap:index==2?metrics.ch:metrics.ic;
        if(!metric)return {};
        factor=*metric;break;
      }
      default: {
        // Each contiguous group follows the same six-axis order.
        const int unit=static_cast<int>(length.unit);
        const int group=(unit-static_cast<int>(LengthUnit::Vw))/6;
        const int axis=(unit-static_cast<int>(LengthUnit::Vw))%6;
        std::optional<double> w,h;
        switch(group) {
          case 0: case 2: w=context.viewportWidth;h=context.viewportHeight;break;
          case 1: w=context.smallViewportWidth;h=context.smallViewportHeight;break;
          case 3: w=context.dynamicViewportWidth;h=context.dynamicViewportHeight;break;
          default:return {};
        }
        auto viewport=viewportFactor(axis,w,h);
        if(!viewport)return {};
        factor=*viewport;
        break;
      }
    }
    const double result = length.value * factor;
    if (!std::isfinite(factor) || factor < 0 || !std::isfinite(result)) return {};
    return result;
  }
  inline std::optional<float> resolveLength(Length length,const LengthContext& context={}) {
    auto result=resolveLengthDouble(length,context);
    if(!result||std::abs(*result)>std::numeric_limits<float>::max())return {};
    return float(*result);
  }
}
