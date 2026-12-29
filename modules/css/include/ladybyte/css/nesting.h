#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>

#include <expected>

namespace ladybyte::css {
  /// Detect style nesting in supported group rules, without modifying syntax.
  LB_CSS_API bool hasNesting(const Stylesheet&);
  /// Lower standard CSS nesting to ordered style rules and group blocks.
  /// Unlike Sass expansion, & represents :is(parent-selector-list).
  /// The original AST and declaration provenance remain intact.
  LB_CSS_API std::expected<Stylesheet,Diagnostic> expandNesting(const Stylesheet&);
}
