#include <ladybyte/css/detail/property_dependencies.h>

#include <algorithm>

namespace ladybyte::css::detail {
  DependencyState PropertyDependencyTracker::state(const DependencyKey& key) const {
    auto entry=entries_.find(key);
    return entry==entries_.end()?DependencyState::Unseen:entry->second.state;
  }

  void PropertyDependencyTracker::markCycle(const DependencyKey& key) {
    auto& entry=entries_[key];
    entry.state=DependencyState::Cyclic;
    entry.value.reset();
  }

  std::optional<std::string> PropertyDependencyTracker::resolve(const DependencyKey& key,const Evaluate& evaluate) {
    auto& entry=entries_[key];
    if(entry.state==DependencyState::Computed)return entry.value;
    if(entry.state==DependencyState::Cyclic||entry.state==DependencyState::Invalid||entry.state==DependencyState::Limit)return {};
    if(entry.state==DependencyState::Evaluating) {
      const auto cycle=std::ranges::find(active_,key);
      if(cycle!=active_.end())for(auto i=cycle;i!=active_.end();++i)markCycle(*i);
      else markCycle(key);
      return {};
    }
    if(active_.size()>=128) {
      // A resource bound is distinct from a semantic dependency cycle.
      entry.state=DependencyState::Limit;
      for(const auto& active:active_) {
        auto& pending=entries_.at(active);
        pending.state=DependencyState::Limit;pending.value.reset();
      }
      return {};
    }
    entry.state=DependencyState::Evaluating;
    active_.push_back(key);
    std::optional<std::string> value;
    try {
      value=evaluate?evaluate():std::nullopt;
    } catch(...) {
      active_.pop_back();
      if(entry.state==DependencyState::Evaluating)entry.state=DependencyState::Invalid;
      entry.value.reset();
      throw;
    }
    active_.pop_back();
    if(entry.state==DependencyState::Cyclic||entry.state==DependencyState::Limit)return {};
    entry.value=std::move(value);
    entry.state=entry.value?DependencyState::Computed:DependencyState::Invalid;
    return entry.value;
  }
}
