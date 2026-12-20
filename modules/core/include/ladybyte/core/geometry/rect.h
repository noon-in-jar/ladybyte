#pragma once

#include <cstdint>
#include <type_traits>

#include <ladybyte/core/math/types.h>

namespace ladybyte::core {
  /// Axis-aligned rectangle with exclusive right and bottom edges.
  /// @tparam T Coordinate scalar.
  template <typename T>
  struct Rect {
      T x{}, y{}, width{}, height{};

      /// True unless both extents are positive.
      constexpr bool empty() const {
        return !(width > 0 && height > 0);
      }

      /// Test point p including the top and left edges.
      constexpr bool contains(math::Vec2T<T> p) const {
        return containsAxis(x, width, p.x) && containsAxis(y, height, p.y);
      }

    private:
      static constexpr bool containsAxis(T start, T extent, T point) {
        if constexpr (std::is_integral_v<T>) {
          // Compare unsigned distances so the far edge can exceed the range of T.
          using U = std::uintmax_t;
          return extent > 0 && point >= start && U(point) - U(start) < U(extent);
        } else {
          return point >= start && point < start + extent;
        }
      }
  };
}  // namespace ladybyte::core
