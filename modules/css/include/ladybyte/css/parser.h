#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <expected>
#include <string_view>

namespace ladybyte::css {
  /// Decode one url() or a quoted import string, without resolving or opening it.
  LB_CSS_API std::expected<std::string, Diagnostic> parseUrl(const Node& declaration,
    std::string_view value);
  /// Parse structural CSS. The returned tree owns its text.
  LB_CSS_API std::expected<Stylesheet, Diagnostic> parse(std::string_view source);
}  // namespace ladybyte::css
