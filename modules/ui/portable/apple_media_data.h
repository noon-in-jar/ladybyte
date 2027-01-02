#pragma once
#include <atomic>
#include <optional>

namespace ladybyte::ui::portable_detail {
  // One snapshot per monitor session. Never reuse it after cancellation.
  // A late callback may retain this object, but cannot restore its value.
  class AppleDataPathSnapshot {
    public:
      // Only a satisfied, currently observed default path establishes the
      // effective Low Data Mode preference. No claim about other interfaces.
      bool observe(bool satisfied,std::optional<bool> constrained) noexcept {
        const int next=satisfied&&constrained?(*constrained?1:0):unknown;
        auto current=value_.load();
        while(current!=stopped&&current!=next) {
          if(value_.compare_exchange_weak(current,next))return true;
        }
        return false;
      }
      void cancel() noexcept {value_.store(stopped);}
      std::optional<bool> preference() const noexcept {
        const auto current=value_.load();
        if(current==0)return false;
        if(current==1)return true;
        return {};
      }
      bool active() const noexcept {return value_.load()!=stopped;}
    private:
      static constexpr int unknown=-1,stopped=-2;
      std::atomic<int> value_{unknown};
  };
}
