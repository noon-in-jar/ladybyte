#pragma once
#include <ladybyte/css/property.h>
#include <ladybyte/css/detail/length.h>
#include <ladybyte/css/export.h>

namespace ladybyte::css::detail {
  // Shared typed scalar/list foundation. Image, URL, transform and color
  // computation will be added with their contextual resource/paint models;
  // an unsupported syntax is not silently treated as a valid typed value.
  LB_CSS_API std::optional<std::string> computeRegisteredPrimitive(
    const PropertyRegistrationCandidate&,std::string_view value,bool initial,
    const LengthContext& context={});
}
