#pragma once

#include <ladybyte/core/math/types.h>

#include <cmath>
#include <concepts>
#include <stdexcept>

namespace ladybyte::core {
  template<std::floating_point T>
  struct Transform2DT {
      math::Vec2T<T> position{0};
      T rotation{0};  // Radians.
      math::Vec2T<T> scale{1};

      math::Mat3T<T> matrix() const {
        const T c = std::cos(rotation);
        const T s = std::sin(rotation);
        // Columns are the rotated, scaled local axes and the translated origin.
        return {{c * scale.x, s * scale.x, 0},
                {-s * scale.y, c * scale.y, 0},
                {position.x, position.y, 1}};
      }

      math::Mat3T<T> inverse_matrix() const {
        if (scale.x == 0 || scale.y == 0) {
          throw std::domain_error("Cannot invert a transform with zero scale");
        }
        return glm::inverse(matrix());
      }

      math::Vec2T<T> transform_point(math::Vec2T<T> point) const {
        return math::Vec2T<T>(matrix() * math::Vec3T<T>(point, 1));
      }

      math::Vec2T<T> transform_vector(math::Vec2T<T> vector) const {
        return math::Vec2T<T>(matrix() * math::Vec3T<T>(vector, 0));
      }
  };

  using Transform2D = Transform2DT<float>;
}  // namespace ladybyte::core
