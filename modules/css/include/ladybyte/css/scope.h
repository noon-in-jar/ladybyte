#pragma once
#include <ladybyte/css/export.h>

#include <optional>
#include <string>
#include <string_view>

namespace ladybyte::css {
  // The @scope prelude has two optional selector lists; keep their
  // authored token ranges so the shared selector engine can compile them
  // against the outer and inner scoping roots respectively.
  struct ScopePrelude {
    std::optional<std::string> start;
    std::optional<std::string> limit;
    bool operator==(const ScopePrelude&) const = default;
  };

  // Parses the grouping prelude, not selector semantics. A missing start
  // denotes the stylesheet's owner/tree root. The selector engine must
  // reject invalid selector lists and pseudo-elements before use.
  LB_CSS_API std::optional<ScopePrelude> parseScopePrelude(std::string_view);
  // Rewrite only implicit anchoring and the zero-specificity nesting
  // selector. Ordinary compounds and their specificity are unchanged.
  LB_CSS_API std::optional<std::string> scopeSelectorText(std::string_view, bool relative);
}
