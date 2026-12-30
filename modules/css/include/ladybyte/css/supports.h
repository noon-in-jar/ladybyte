#pragma once
#include <ladybyte/css/export.h>

#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace ladybyte::css {
  struct Node;
  struct Stylesheet;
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

  /// Static feature decisions for one authored stylesheet. Compute once
  /// using actual backend capabilities; reuse across viewport changes.
  class SupportsSelection;
  LB_CSS_API SupportsSelection compileSupportsSelection(const Stylesheet&,const SupportsEnvironment&);
  class LB_CSS_API SupportsSelection {
    std::map<std::string,bool,std::less<>> conditions_;
    friend SupportsSelection compileSupportsSelection(const Stylesheet&,const SupportsEnvironment&);
  public:
    bool empty()const{return conditions_.empty();}
    bool matches(std::string_view condition)const {
      auto found=conditions_.find(condition);
      return found!=conditions_.end()&&found->second;
    }
  };
  LB_CSS_API bool isSupportsRule(const Node&);
}
