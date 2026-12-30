#pragma once
#include <ladybyte/css/property.h>
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/detail/color_operand.h>
#include <ladybyte/css/export.h>

namespace ladybyte::css::detail {
  struct RegisteredColorContext {
    std::function<std::optional<bool>()> darkScheme;
    std::function<std::optional<FunctionalColor>(SystemColor)> system;
    bool validation{};
  };
  // Shared typed scalar/list foundation. Image, URL and transform
  // computation will be added with their contextual resource models;
  // an unsupported syntax is not silently treated as a valid typed value.
  LB_CSS_API std::optional<std::string> computeRegisteredPrimitive(
    const PropertyRegistrationCandidate&,std::string_view value,bool initial,
    const LengthContext& context={},const RegisteredColorContext& color={});
}
