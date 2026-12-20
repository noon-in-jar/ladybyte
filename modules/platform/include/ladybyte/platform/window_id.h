#pragma once

#include <compare>
#include <cstdint>

namespace ladybyte::platform {
  /// Non-owning lookup key. Zero denotes no target.
  struct WindowId {
      std::uint64_t value = 0;
      constexpr auto operator<=>(const WindowId&) const = default;
  };
}  // namespace ladybyte::platform
