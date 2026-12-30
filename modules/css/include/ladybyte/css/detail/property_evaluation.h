#pragma once
#include <ladybyte/css/detail/property_dependencies.h>
#include <ladybyte/css/variables.h>

namespace ladybyte::css::detail {
  class RegisteredPropertyEvaluation;
  using PropertyLayerFallbacks=std::map<std::string,std::vector<std::string>,std::less<>>;
  using ContextualPropertyComputer=std::function<std::optional<std::string>(
    const PropertyRegistrationCandidate&,std::string_view value,bool initial,
    const PropertyUnitDependencies&,RegisteredPropertyEvaluation&)>;

  /// Lazy evaluation for one element, including registered variables and
  /// computed ordinary-property dependencies. The parent contains already
  /// computed values; the transaction never mutates the parent.
  class LB_CSS_API RegisteredPropertyEvaluation {
    public:
      RegisteredPropertyEvaluation(CustomProperties specified,CustomProperties inherited,
        EnvironmentValues environment,const RegisteredProperties& registry,ContextualPropertyComputer,PropertyLayerFallbacks fallbacks={});
      std::optional<std::string> variable(std::string_view name);
      std::optional<std::string> substitute(std::string_view source);
      std::optional<std::string> external(const DependencyKey&,const PropertyDependencyTracker::Evaluate&);
      DependencyState state(const DependencyKey& key) const {return tracker_.state(key);}
      CustomProperties all();
    private:
      const PropertyRegistrationCandidate* registration(std::string_view)const;
      std::optional<std::string> initial(const PropertyRegistrationCandidate&);
      std::optional<std::string> inherited(std::string_view,const PropertyRegistrationCandidate*);
      std::optional<std::string> defaultValue(std::string_view,const PropertyRegistrationCandidate*);
      std::optional<std::string> specifiedValue(const std::string&,const PropertyRegistrationCandidate*);
      std::optional<std::string> rollback(const std::string&,const PropertyRegistrationCandidate*);
      PropertyUnitDependencies dependencies(const std::string&);
      void markVariableCycles();
      CustomProperties specified_,inherited_,defaults_;
      PropertyLayerFallbacks fallbacks_;
      std::map<std::string,std::size_t,std::less<>> rollbackIndex_;
      EnvironmentValues environment_;
      const RegisteredProperties& registry_; // document registry lives through this short-lived transaction
      ContextualPropertyComputer compute_;
      PropertyDependencyTracker tracker_;
      std::size_t budget_=8*1024*1024;
  };
}
