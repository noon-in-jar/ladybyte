#pragma once

#include <ladybyte/core/math/types.h>

#include <cmath>
#include <concepts>
#include <stdexcept>

namespace ladybyte::core {
  /// Local scale, rotation and translation, initially identity.
  /// @tparam T Floating-point scalar.
  template<std::floating_point T>
  struct Transform2DT {
      math::Vec2T<T> position{0};
      T rotation{0};  // Radians.
      math::Vec2T<T> scale{1};

      /// Return the homogeneous matrix acting on column vectors.
      math::Mat3T<T> matrix() const {
        const T c = std::cos(rotation);
        const T s = std::sin(rotation);
        // Columns are the rotated, scaled local axes and the translated origin.
        return {{c * scale.x, s * scale.x, 0},
                {-s * scale.y, c * scale.y, 0},
                {position.x, position.y, 1}};
      }

      /// Return the inverse matrix.
      /// @throws std::domain_error if any scale component is zero.
      math::Mat3T<T> inverse_matrix() const {
        if (scale.x == 0 || scale.y == 0) {
          throw std::domain_error("Cannot invert a transform with zero scale");
        }
        return glm::inverse(matrix());
      }

      /// Transform a position including translation.
      math::Vec2T<T> transform_point(math::Vec2T<T> point) const {
        return math::Vec2T<T>(matrix() * math::Vec3T<T>(point, 1));
      }

      /// Transform a direction without translation.
      math::Vec2T<T> transform_vector(math::Vec2T<T> vector) const {
        return math::Vec2T<T>(matrix() * math::Vec3T<T>(vector, 0));
      }
  };

  using Transform2D = Transform2DT<float>;
}  // namespace ladybyte::core
