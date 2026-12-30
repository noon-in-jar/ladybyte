#pragma once
#include <ladybyte/css/ast.h>
#include <ladybyte/css/export.h>
#include <ladybyte/css/layers.h>
#include <functional>
#include <map>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::css {
  // The interoperable @property block grammar. The syntax alternatives
  // are ordered: the first type matching a computed value wins.
  enum class PropertySyntaxType {
    Literal, Length, Number, Percentage, LengthPercentage, String, Color,
    Image, Url, Integer, Angle, Time, Resolution, TransformFunction,
    TransformList, CustomIdent
  };
  enum class PropertyMultiplier { Single, SpaceList, CommaList };
  struct PropertySyntaxComponent {
    PropertySyntaxType type{};
    PropertyMultiplier multiplier=PropertyMultiplier::Single;
    std::string literal; // decoded, case-sensitive <custom-ident>
    bool operator==(const PropertySyntaxComponent&) const = default;
  };
  struct PropertySyntax {
    bool universal{};
    std::vector<PropertySyntaxComponent> alternatives;
    bool operator==(const PropertySyntax&) const = default;
  };
  struct PropertyRegistrationCandidate {
    std::string name;
    PropertySyntax syntax;
    bool inherits{};
    // Disengaged is the guaranteed-invalid initial value for universal syntax;
    // a present empty value is not the same as a missing descriptor.
    std::optional<std::string> initialValue;
    // Retain the origin for the eventual typed URL/image value resolver.
    std::string sourceUri;
  };

  LB_CSS_API std::optional<PropertySyntax> parsePropertySyntax(std::string_view decoded);
  // Parse descriptors and reject malformed rules without disrupting adjacent
  // style rules. This is intentionally a candidate, not an active registration:
  // the typed independent initial value must still be validated before
  // installing it into the document registry.
  LB_CSS_API std::optional<PropertyRegistrationCandidate> parsePropertyRegistrationCandidate(const Node&);

  using RegisteredProperties=std::map<std::string,PropertyRegistrationCandidate,std::less<>>;
  // The evaluator returns a computed token stream, not the original spelling.
  // It also checks independence for initial values. Null means the value
  // violates the registered type or cannot be computed in this context.
  using PropertyValueComputer=std::function<std::optional<std::string>(
    const PropertyRegistrationCandidate&,std::string_view,bool initial)>;

  /// Build a registry from active document stylesheets in document order.
  /// Name-defining rules inside @scope are global; named layers have normal
  /// (not important) precedence. Conditional groups are not flattened until
  /// the caller can establish their actual active state.
  class LB_CSS_API PropertyRegistry {
    public:
      void append(const Stylesheet&,const PropertyValueComputer&);
      void append(const Stylesheet&,const PropertyValueComputer&,const MediaEnvironment&);
      void append(const Stylesheet&,const PropertyValueComputer&,const MediaEnvironment&,const SupportsSelection&);
      const RegisteredProperties& properties() const { return properties_; }
    private:
      void appendRules(const std::vector<LayeredRule>&,const PropertyValueComputer&);
      LayerRegistry layers_;
      RegisteredProperties properties_;
      std::map<std::string,LayerRank,std::less<>> ranks_;
  };
}
