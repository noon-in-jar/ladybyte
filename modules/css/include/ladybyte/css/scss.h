#pragma once
#include <ladybyte/css/parser.h>

namespace ladybyte::css {
  /// Parse the supported SCSS subset directly into an owning CSS tree.
  /// Expanded rules retain the original SCSS source ranges.
  LB_CSS_API std::expected<Stylesheet, Diagnostic> parseScss(std::string_view source);
}
