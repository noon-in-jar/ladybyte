#pragma once
#include <ladybyte/animation.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <expected>
#include <optional>
#include <string_view>

namespace ladybyte::css {
  /// Interpret a single timing value. Errors point to the owning declaration.
  LB_CSS_API std::expected<animation::Easing, Diagnostic> parseTimingFunction(
    const Node& declaration);
  /// Decode one url() or a quoted import string, without resolving or opening it.
  LB_CSS_API std::expected<std::string, Diagnostic> parseUrl(const Node& declaration,
    std::string_view value);
  struct ImportRule {
    std::string uri;
    // nullopt = unlayered, empty = anonymous, otherwise an authored layer name.
    std::optional<std::string> layer;
    // Media query list (absent for unconditional imports).
    std::optional<std::string> media;
    // Normalized feature query (a bare declaration receives parentheses).
    std::optional<std::string> supports;
  };
  LB_CSS_API std::expected<ImportRule, Diagnostic> parseImport(const Node&);
  /// Insert already expanded imported rules, preserving each declaration's origin.
  /// Throws when the combined syntax tree would exceed the resource limits.
  LB_CSS_API void appendImportedRules(Stylesheet&, const Node&, const ImportRule&,
    const Stylesheet&);
  /// Parse structural CSS. The returned tree owns its text.
  LB_CSS_API std::expected<Stylesheet, Diagnostic> parse(std::string_view source);
}  // namespace ladybyte::css
