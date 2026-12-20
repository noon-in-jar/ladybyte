#pragma once

namespace ladybyte::core {
  /// Edge distances in left, top, right, bottom order.
  /// @tparam T Coordinate scalar.
  template <typename T>
  struct Insets {
      T left{}, top{}, right{}, bottom{};
      constexpr bool operator==(const Insets&) const = default;
  };
}  // namespace ladybyte::core
