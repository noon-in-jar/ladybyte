#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/// GLM vector, matrix and quaternion aliases. Unsuffixed aliases default to float.
namespace ladybyte::math {
  template<typename T>
  using Vec2T = glm::vec<2, T>;

  template<typename T>
  using Vec3T = glm::vec<3, T>;

  template<typename T>
  using Vec4T = glm::vec<4, T>;

  template<typename T>
  using Mat2T = glm::mat<2, 2, T>;

  template<typename T>
  using Mat3T = glm::mat<3, 3, T>;

  template<typename T>
  using Mat4T = glm::mat<4, 4, T>;

  template<typename T>
  using QuatT = glm::qua<T>;

  using Vec2 = glm::vec2;
  using Vec3 = glm::vec3;
  using Vec4 = glm::vec4;

  using IVec2 = glm::ivec2;
  using IVec3 = glm::ivec3;
  using IVec4 = glm::ivec4;

  using UVec2 = glm::uvec2;
  using UVec3 = glm::uvec3;
  using UVec4 = glm::uvec4;

  using DVec2 = glm::dvec2;
  using DVec3 = glm::dvec3;
  using DVec4 = glm::dvec4;

  using Mat2 = glm::mat2;
  using Mat3 = glm::mat3;
  using Mat4 = glm::mat4;

  using Quat = glm::quat;
}  // namespace ladybyte::math
