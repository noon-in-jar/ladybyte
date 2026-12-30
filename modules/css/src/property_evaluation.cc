#include <ladybyte/css/detail/property_evaluation.h>
#include <ladybyte/css/lexer.h>

#include <algorithm>
#include <set>

namespace ladybyte::css::detail {
  namespace {
    DependencyKey key(std::string_view name){return {DependencyKind::Variable,std::string(name)};}
    std::string cssKeyword(std::string_view value) {
      auto tokens=lex(value);if(!tokens)return {};
      std::optional<std::string> word;
      for(const auto& t:*tokens) {
        if(t.kind==TokenKind::Whitespace||t.kind==TokenKind::Comment||t.kind==TokenKind::End)continue;
        if(word||t.kind!=TokenKind::Identifier)return {};
        word=identifierName(t.text);if(!word)return {};
      }
      if(!word)return {};
      for(auto& c:*word)if(c>='A'&&c<='Z')c+='a'-'A';
      return *word;
    }
  }

  RegisteredPropertyEvaluation::RegisteredPropertyEvaluation(CustomProperties specified,CustomProperties inherited,
      EnvironmentValues environment,const RegisteredProperties& registry,ContextualPropertyComputer compute,PropertyLayerFallbacks fallbacks)
     :specified_(std::move(specified)),inherited_(std::move(inherited)),fallbacks_(std::move(fallbacks)),environment_(std::move(environment)),
     registry_(registry),compute_(std::move(compute)) {
    markVariableCycles();
  }

  const PropertyRegistrationCandidate* RegisteredPropertyEvaluation::registration(std::string_view name)const {
    auto found=registry_.find(name);return found==registry_.end()?nullptr:&found->second;
  }
  std::optional<std::string> RegisteredPropertyEvaluation::initial(const PropertyRegistrationCandidate& property) {
    if(!property.initialValue||!compute_)return {};
    return compute_(property,*property.initialValue,true,{},*this);
  }
  std::optional<std::string> RegisteredPropertyEvaluation::inherited(std::string_view name,const PropertyRegistrationCandidate* property) {
    auto old=inherited_.find(name);
    return old!=inherited_.end()?old->second:property?initial(*property):std::nullopt;
  }
  std::optional<std::string> RegisteredPropertyEvaluation::defaultValue(std::string_view name,const PropertyRegistrationCandidate* property) {
    auto old=defaults_.find(name);
    if(old!=defaults_.end())return old->second;
    auto value=!property||property->inherits?inherited(name,property):initial(*property);
    defaults_.emplace(std::string(name),value);
    return value;
  }

  void RegisteredPropertyEvaluation::markVariableCycles() {
    std::set<std::string,std::less<>> done;
    std::vector<std::string> path;
    std::function<void(const std::string&)> visit=[&](const std::string& name) {
      auto active=std::ranges::find(path,name);
      if(active!=path.end()) {
        for(auto it=active;it!=path.end();++it)tracker_.markCycle(key(*it));
        return;
      }
      if(done.contains(name))return;
      if(path.size()>=128) {
        // Match the existing bounded custom-property graph contract.
        for(const auto& item:path)tracker_.markCycle(key(item));
        tracker_.markCycle(key(name));return;
      }
      path.push_back(name);
      const auto found=specified_.find(name);
      if(found!=specified_.end()&&found->second)
        for(const auto& dep:variableReferences(*found->second))if(specified_.contains(dep))visit(dep);
      path.pop_back();done.insert(name);
    };
    for(const auto& [name,value]:specified_)visit(name);
  }

  PropertyUnitDependencies RegisteredPropertyEvaluation::dependencies(const std::string& name) {
    PropertyUnitDependencies result;
    std::set<std::string,std::less<>> seen;
    std::function<void(const std::string&,size_t)> visit=[&](const std::string& current,size_t depth) {
      if(depth>=128||!seen.insert(current).second)return;
      auto local=specified_.find(current);
      if(local==specified_.end()) {
        // The parent typed value is canonical. Unregistered inherited token
        // streams can still carry relative units into a registered consumer.
        auto property=registration(current);
        auto old=inherited_.find(current);
        if(property&&(!property->inherits||old==inherited_.end())) {
          if(property->initialValue)result.merge(propertyUnitDependencies(*property->initialValue));
        } else if(old!=inherited_.end()&&old->second)result.merge(propertyUnitDependencies(*old->second));
        return;
      }
      if(!local->second)return;
      result.merge(propertyUnitDependencies(*local->second));
      for(const auto& ref:variableReferences(*local->second))visit(ref,depth+1);
    };
    visit(name,0);return result;
  }

  std::optional<std::string> RegisteredPropertyEvaluation::substitute(std::string_view source) {
    if(source.size()>budget_)return {};
    auto value=substituteFunctionsWithLookup(source,[this](const std::string& name){return variable(name);},environment_);
    if(!value||value->size()>budget_)return {};
    budget_-=value->size();
    return value;
  }
  std::optional<std::string> RegisteredPropertyEvaluation::external(const DependencyKey& id,
      const PropertyDependencyTracker::Evaluate& evaluate) {
    if(id.kind==DependencyKind::Variable)return {};
    return tracker_.resolve(id,evaluate);
  }
  std::optional<std::string> RegisteredPropertyEvaluation::rollback(const std::string& name,const PropertyRegistrationCandidate* property) {
    auto chain=fallbacks_.find(name);
    if(chain==fallbacks_.end())return defaultValue(name,property);
    auto& index=rollbackIndex_[name];
    if(index>=chain->second.size()||index>=128)return defaultValue(name,property);
    // The static cycle graph is formed from the cascade winners. When
    // computed substitution selects a lower declaration, only its actual
    // dependency lookups enter the active transaction. Inactive fallback
    // branches of that previously losing declaration cannot retroactively
    // invalidate a computed consumer.
    specified_[name]=chain->second[index++];
    return specifiedValue(name,property);
  }
  std::optional<std::string> RegisteredPropertyEvaluation::specifiedValue(const std::string& name,
      const PropertyRegistrationCandidate* property) {
    const auto& raw=specified_.at(name);
    if(!raw)return property?defaultValue(name,property):std::nullopt;
    auto word=cssKeyword(*raw);
    auto wide=[&](const std::string& keyword)->std::optional<std::optional<std::string>> {
      if(keyword=="initial")return std::optional<std::optional<std::string>>{std::in_place,property?initial(*property):std::nullopt};
      if(keyword=="inherit")return std::optional<std::optional<std::string>>{std::in_place,inherited(name,property)};
      if(keyword=="revert-layer")return std::optional<std::optional<std::string>>{std::in_place,rollback(name,property)};
      if(keyword=="unset"||keyword=="revert")
        return std::optional<std::optional<std::string>>{std::in_place,defaultValue(name,property)};
      return {};
    };
    if(auto value=wide(word))return *value;
    auto value=substitute(*raw);
    if(!value)return property?defaultValue(name,property):std::nullopt;
    if(auto computed=wide(cssKeyword(*value)))return *computed;
    if(!property)return value;
    if(!compute_)return defaultValue(name,property);
    auto units=property->syntax.universal?PropertyUnitDependencies{}:dependencies(name);
    if(auto computed=compute_(*property,*value,false,units,*this))return computed;
    return defaultValue(name,property);
  }
  std::optional<std::string> RegisteredPropertyEvaluation::variable(std::string_view name) {
    const auto* property=registration(name);
    const auto entry=specified_.find(name);
    if(entry==specified_.end())return defaultValue(name,property);
    const auto id=key(name);
    auto value=tracker_.resolve(id,[&]{return specifiedValue(entry->first,property);});
    const auto state=tracker_.state(id);
    if(state==DependencyState::Cyclic||state==DependencyState::Limit)
      return property?defaultValue(name,property):std::nullopt;
    return value;
  }
  CustomProperties RegisteredPropertyEvaluation::all() {
    CustomProperties result=inherited_;
    for(const auto& [name,registration]:registry_)result.insert_or_assign(name,variable(name));
    for(const auto& [name,value]:specified_)result.insert_or_assign(name,variable(name));
    return result;
  }
}
