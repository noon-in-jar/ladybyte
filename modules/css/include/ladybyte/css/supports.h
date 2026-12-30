#pragma once
#include <ladybyte/css/export.h>

#include <functional>
#include <string_view>

namespace ladybyte::css {
  /// Capability predicates describe the actual installed style engine, not
  /// computed values of a particular widget. No predicate means unsupported.
  /// Views are borrowed only for the duration of a call. Declaration names
  /// are decoded (ASCII lowercased except custom properties); values preserve
  /// their authored component text, without a trailing !important.
  struct SupportsEnvironment {
    std::function<bool(std::string_view property,std::string_view value)> declaration;
    std::function<bool(std::string_view selector)> selector;
  };

  /// Evaluate the CSS Conditional Rules condition grammar. Unknown
  /// general-enclosed operands are false; invalid top-level conditions
  /// never match. This does not apply or validate a stylesheet.
  LB_CSS_API bool matchesSupportsCondition(std::string_view,const SupportsEnvironment&);
}
