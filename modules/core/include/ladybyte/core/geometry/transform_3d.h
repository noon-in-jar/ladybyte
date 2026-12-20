#pragma once

#include <ladybyte/core/math/types.h>

#include <glm/ext/matrix_transform.hpp>

#include <concepts>
#include <stdexcept>

namespace ladybyte::core {
  /// Local scale, rotation and translation, initially identity.
  /// @tparam T Floating-point scalar.
  template<std::floating_point T>
  struct Transform3DT {
      math::Vec3T<T> position{0};
      math::QuatT<T> rotation{1, 0, 0, 0};  // Unit quaternion.
      math::Vec3T<T> scale{1};

      /// Return the homogeneous matrix acting on column vectors.
      math::Mat4T<T> matrix() const {
        const auto translation = glm::translate(math::Mat4T<T>(1), position);
        return glm::scale(translation * glm::mat4_cast(rotation), scale);
      }

      /// Return the inverse matrix.
      /// @throws std::domain_error if any scale component is zero.
      math::Mat4T<T> inverse_matrix() const {
        if (scale.x == 0 || scale.y == 0 || scale.z == 0) {
          throw std::domain_error("Cannot invert a transform with zero scale");
        }
        return glm::inverse(matrix());
      }

      /// Transform a position including translation.
      math::Vec3T<T> transform_point(math::Vec3T<T> point) const {
        return math::Vec3T<T>(matrix() * math::Vec4T<T>(point, 1));
      }

      /// Transform a direction without translation.
      math::Vec3T<T> transform_vector(math::Vec3T<T> vector) const {
        return math::Vec3T<T>(matrix() * math::Vec4T<T>(vector, 0));
      }
  };

  using Transform3D = Transform3DT<float>;
}  // namespace ladybyte::core
