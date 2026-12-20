#pragma once

namespace ladybyte::core {
  template <typename T>
  struct Size {
      T width{}, height{};

      constexpr bool operator==(const Size&) const = default;
  };
}  // namespace ladybyte::core
