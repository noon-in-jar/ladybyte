#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <expected>
#include <string_view>

namespace ladybyte::css {
  /// Parse structural CSS. The returned tree owns its text.
  LB_CSS_API std::expected<Stylesheet, Diagnostic> parse(std::string_view source);
}  // namespace ladybyte::css
