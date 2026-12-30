#pragma once
#include <ladybyte/css/detail/color_function.h>
#include <ladybyte/css/detail/system_color.h>
#include <functional>
#include <variant>
#include <utility>

namespace ladybyte::css::detail {
  // At computed-value time a color may still refer to the current
  // foreground or a native system role. Keep that reference distinct
  // from a literal so it cannot be quantized or resolved prematurely.
  struct CurrentColorOperand {
    bool operator==(const CurrentColorOperand&) const = default;
  };
  using ColorOperand=std::variant<FunctionalColor,CurrentColorOperand,SystemColor>;

  inline std::optional<ColorOperand> parseColorOperand(std::string_view source,
                                                       const LengthContext& refs={}) {
    if(colorKeyword(source)=="currentcolor")return CurrentColorOperand{};
    if(auto role=systemColor(source))return *role;
    if(auto color=parseAbsoluteColor(source,refs))return std::move(*color);
    return {};
  }

  // The caller supplies the appropriate inherited or same-element
  // foreground and the actual host's palette at the point of resolution.
  // An unavailable context remains missing, never a fabricated black.
  struct ColorLookup {
    std::optional<FunctionalColor> current;
    std::function<std::optional<FunctionalColor>(SystemColor)> system;
  };
  inline std::optional<FunctionalColor> resolveColorOperand(const ColorOperand& operand,
                                                             const ColorLookup& lookup) {
    if(const auto* literal=std::get_if<FunctionalColor>(&operand))return *literal;
    if(std::holds_alternative<CurrentColorOperand>(operand))return lookup.current;
    return lookup.system?lookup.system(std::get<SystemColor>(operand)):std::nullopt;
  }
}
