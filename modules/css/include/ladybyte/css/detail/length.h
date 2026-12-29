#pragma once
#include <ladybyte/css/detail/number.h>
#include <ladybyte/css/lexer.h>

#include <limits>
#include <algorithm>
#include <optional>

namespace ladybyte::css::detail {
  // A length retains its unit until the caller supplies the reference
  // required by the property. Missing geometry is not the same as zero.
  enum class LengthUnit { Px, Em, Rem, Percent, Vw, Vh, Vi, Vb, Vmin, Vmax };
  struct Length {
    double value{};
    LengthUnit unit{LengthUnit::Px};
  };
  struct LengthContext {
    std::optional<double> em, rem, percentage, viewportWidth, viewportHeight;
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
      {"vmin",LengthUnit::Vmin,1}, {"vmax",LengthUnit::Vmax,1},
      {"vw",LengthUnit::Vw,1}, {"vh",LengthUnit::Vh,1},
      {"vi",LengthUnit::Vi,1}, {"vb",LengthUnit::Vb,1},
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

  inline std::optional<float> resolveLength(Length length, const LengthContext& context = {}) {
    double factor = 1;
    switch (length.unit) {
      case LengthUnit::Px: break;
      case LengthUnit::Em: if (!context.em) return {}; factor=*context.em; break;
      case LengthUnit::Rem: if (!context.rem) return {}; factor=*context.rem; break;
      case LengthUnit::Percent: if (!context.percentage) return {}; factor=*context.percentage/100; break;
      // Ladybyte's current writing mode is horizontal-tb (including RTL).
      // The inline/block viewport axes therefore map to width/height.
      case LengthUnit::Vi: case LengthUnit::Vw:
        if(!context.viewportWidth)return {};factor=*context.viewportWidth/100;break;
      case LengthUnit::Vb: case LengthUnit::Vh:
        if(!context.viewportHeight)return {};factor=*context.viewportHeight/100;break;
      case LengthUnit::Vmin: case LengthUnit::Vmax:
        if(!context.viewportWidth||!context.viewportHeight||
          !std::isfinite(*context.viewportWidth)||*context.viewportWidth<0||
          !std::isfinite(*context.viewportHeight)||*context.viewportHeight<0)return {};
        factor=(length.unit==LengthUnit::Vmin?std::min(*context.viewportWidth,*context.viewportHeight):
          std::max(*context.viewportWidth,*context.viewportHeight))/100;break;
    }
    const double result = length.value * factor;
    if (!std::isfinite(factor) || factor < 0 || !std::isfinite(result) ||
        std::abs(result) > std::numeric_limits<float>::max()) return {};
    return static_cast<float>(result);
  }
}
