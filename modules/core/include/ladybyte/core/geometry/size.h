#pragma once

namespace ladybyte::core {
  /// Width and height in units chosen by the caller.
  /// @tparam T Coordinate scalar.
  template <typename T>
  struct Size {
      T width{}, height{};

      constexpr bool operator==(const Size&) const = default;
  };
}  // namespace ladybyte::core
