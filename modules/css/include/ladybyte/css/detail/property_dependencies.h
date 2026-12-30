#pragma once
#include <ladybyte/css/export.h>

#include <compare>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::css::detail {
  // A registered variable may depend on computed typography at the same
  // element, which may in turn reference a variable. Distinguish the two
  // domains even if a string has the same spelling.
  enum class DependencyKind { Variable, FontSize, FontAppearance, LineHeight, ColorScheme };
  struct DependencyKey {
    DependencyKind kind{};
    std::string name;
    auto operator<=>(const DependencyKey&) const = default;
  };
  enum class DependencyState { Unseen, Evaluating, Computed, Invalid, Cyclic, Limit };

  // Per-element computation transaction. Variable and ordinary-property
  // evaluators can recurse through the same instance. A re-entry marks
  // just the active cycle; no provisional typography or default token
  // obtained while unwinding is allowed to turn a cyclic node into success.
  class LB_CSS_API PropertyDependencyTracker {
    public:
      using Evaluate=std::function<std::optional<std::string>()>;
      std::optional<std::string> resolve(const DependencyKey&,const Evaluate&);
      DependencyState state(const DependencyKey&) const;
      // The unregistered CSS dependency graph also includes references in
      // unused fallback branches. Mark such statically known cycles before
      // resolving variables on demand.
      void markCycle(const DependencyKey&);
    private:
      struct Entry {
        DependencyState state=DependencyState::Unseen;
        std::optional<std::string> value;
      };
      std::map<DependencyKey,Entry> entries_;
      std::vector<DependencyKey> active_;
  };

  struct PropertyUnitDependencies {
    bool elementFont{},rootFont{},elementMetrics{},rootMetrics{},elementLine{},rootLine{},container{};
    bool operator==(const PropertyUnitDependencies&) const=default;
    void merge(const PropertyUnitDependencies& other) {
      elementFont|=other.elementFont;rootFont|=other.rootFont;
      elementMetrics|=other.elementMetrics;rootMetrics|=other.rootMetrics;
      elementLine|=other.elementLine;rootLine|=other.rootLine;container|=other.container;
    }
  };
  // Lexically identify actual dimension units, including those in nested
  // function/fallback tokens. Ignore strings, comments and plain identifiers.
  LB_CSS_API PropertyUnitDependencies propertyUnitDependencies(std::string_view);
}
