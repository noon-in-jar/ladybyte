#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>
#include <ladybyte/css/property.h>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace ladybyte::css {
  /// A null value is guaranteed-invalid; an engaged empty string is valid.
  using CustomProperties = std::map<std::string, std::optional<std::string>, std::less<>>;

  /// Host-provided CSS environment variables, never process environment variables.
  using EnvironmentValues = std::map<std::string,std::string,std::less<>>;

  /// Decode one valid CSS identifier, preserving case and Unicode escapes.
  LB_CSS_API std::optional<std::string> identifierName(std::string_view);
  /// Decode one valid CSS string token, including Unicode escapes and continuations.
  LB_CSS_API std::optional<std::string> stringValue(std::string_view);
  /// Decode a CSS custom-property identifier, preserving its case.
  LB_CSS_API std::optional<std::string> customPropertyName(std::string_view);
  /// Only actual var() function tokens count, never quoted text or comments.
  LB_CSS_API bool hasVar(std::string_view);
  /// Check var() argument syntax without evaluating names or fallbacks.
  LB_CSS_API bool validVarSyntax(std::string_view);
  /// Substitute using an already computed environment. Null means invalid at
  /// computed-value time; an explicit (possibly empty) fallback is supported.
  LB_CSS_API std::optional<std::string> substituteVars(std::string_view, const CustomProperties&);

  /// Actual var() or env() function tokens, excluding strings and comments.
  LB_CSS_API bool hasSubstitution(std::string_view);
  LB_CSS_API bool validSubstitutionSyntax(std::string_view);
  LB_CSS_API std::optional<std::string> substituteFunctions(std::string_view,
    const CustomProperties&, const EnvironmentValues& = {});

  /// Resolve values lazily from a computed-value transaction. Unused
  /// fallbacks are not evaluated, preserving the actual consumer dependency.
  using VariableLookup = std::function<std::optional<std::string>(const std::string&)>;
  LB_CSS_API std::optional<std::string> substituteFunctionsWithLookup(std::string_view,
    const VariableLookup&,const EnvironmentValues& = {});
  /// All syntactic var() references, including unused fallback branches.
  /// This intentionally differs from the lazy consumer lookup above.
  LB_CSS_API std::vector<std::string> variableReferences(std::string_view);

  /// Feed matching declarations in ascending specificity/source order, then
  /// inline declarations. Important custom declarations win over non-important
  /// ones on this element. Inherited values have already been computed.
  class LB_CSS_API CustomPropertyCascade {
    public:
      bool add(const Node&);
      /// Winning specified tokens before substitution; importance and source
      /// order have already been applied by add().
      CustomProperties specified() const;
      CustomProperties compute(const CustomProperties& inherited = {}) const;
      CustomProperties compute(const CustomProperties& inherited, const EnvironmentValues&) const;
      CustomProperties compute(const CustomProperties& inherited,const EnvironmentValues&,
        const RegisteredProperties&,const PropertyValueComputer&) const;
    private:
      struct Entry { std::string value; bool important{}; };
      std::map<std::string, Entry, std::less<>> entries_;
  };
}
