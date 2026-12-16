#include "internal/glm_matrix.h"

#include <ladybyte/math/quaternion.h>

#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace ladybyte::math {

	namespace {

		template <Real T>
		auto toGlm(Quaternion<T> value) noexcept {
			return glm::qua<T>{value.w, value.x, value.y, value.z};
		}

		template <Real T>
		Quaternion<T> fromGlm(const glm::qua<T>& value) noexcept {
			return {value.x, value.y, value.z, value.w};
		}

		template <Real T>
		auto unitGlm(Quaternion<T> value) noexcept {
			const auto unit = normalize(Vector<T, 4>{value.x, value.y, value.z, value.w});
			if (unit == Vector<T, 4>{}) {
				return glm::qua<T>{T{1}, T{0}, T{0}, T{0}};
			}
			return glm::qua<T>{unit.w(), unit.x(), unit.y(), unit.z()};
		}

	}  // namespace

	template <Real T>
	Quaternion<T> Quaternion<T>::fromAxisAngle(Vector<T, 3> axis, BasicRadians<T> angle) noexcept {
		const auto unit = normalize(axis);
		if (unit == Vector<T, 3>{}) {
			return {};
		}
		return fromGlm(glm::angleAxis(angle.value, detail::toGlm(unit)));
	}

	template <Real T>
	Quaternion<T>
	Quaternion<T>::fromEulerXYZ(BasicRadians<T> x, BasicRadians<T> y, BasicRadians<T> z) noexcept {
		return fromGlm(glm::qua<T>{glm::vec<3, T>{x.value, y.value, z.value}});
	}

	template <Real T>
	Quaternion<T> Quaternion<T>::fromMatrix(const Matrix<T, 3>& rotation) noexcept {
		return fromGlm(glm::quat_cast(detail::toGlm(rotation)));
	}

	template <Real T>
	Quaternion<T> Quaternion<T>::fromDirections(Vector<T, 3> from, Vector<T, 3> to) noexcept {
		const auto start = normalize(from);
		const auto end = normalize(to);
		if (start == Vector<T, 3>{} || end == Vector<T, 3>{}) {
			return {};
		}

		const auto axis = cross(start, end);
		if (axis != Vector<T, 3>{}) {
			return fromAxisAngle(axis, BasicRadians<T>{atan2(length(axis), dot(start, end))});
		}
		// GLM chooses a perpendicular rotation axis for exact opposite
		// directions.
		return fromGlm(glm::qua<T>{detail::toGlm(start), detail::toGlm(end)});
	}

	template <Real T>
	Matrix<T, 3> Quaternion<T>::toMat3() const noexcept {
		return detail::fromGlm(glm::mat3_cast(unitGlm(*this)));
	}

	template <Real T>
	Matrix<T, 4> Quaternion<T>::toMat4() const noexcept {
		return detail::fromGlm(glm::mat4_cast(unitGlm(*this)));
	}

	template <Real T>
	Quaternion<T> operator*(Quaternion<T> a, Quaternion<T> b) noexcept {
		return fromGlm(toGlm(a) * toGlm(b));
	}

	template <Real T>
	Quaternion<T> inverse(Quaternion<T> value) noexcept {
		const Vector<T, 4> components{value.x, value.y, value.z, value.w};
		const T magnitude = detail::maxMagnitude(components);
		const auto scaled = components / magnitude;
		const auto inverted =
		    glm::inverse(glm::qua<T>{scaled.w(), scaled.x(), scaled.y(), scaled.z()});
		return {inverted.x / magnitude,
		        inverted.y / magnitude,
		        inverted.z / magnitude,
		        inverted.w / magnitude};
	}

	template <Real T>
	Quaternion<T> normalize(Quaternion<T> value) noexcept {
		return fromGlm(unitGlm(value));
	}

	template <Real T>
	Vector<T, 3> rotate(Quaternion<T> rotation, Vector<T, 3> value) noexcept {
		return detail::fromGlm(unitGlm(rotation) * detail::toGlm(value));
	}

	template <Real T>
	Quaternion<T> nlerp(Quaternion<T> a, Quaternion<T> b, T weight) noexcept {
		const auto start = unitGlm(a);
		auto end = unitGlm(b);
		if (glm::dot(start, end) < T{0}) {
			end = -end;
		}
		return normalize(lerp(fromGlm(start), fromGlm(end), weight));
	}

	template <Real T>
	Quaternion<T> slerp(Quaternion<T> a, Quaternion<T> b, T weight) noexcept {
		return normalize(fromGlm(glm::slerp(unitGlm(a), unitGlm(b), weight)));
	}

	template <Real T>
	BasicRadians<T> angularDistance(Quaternion<T> a, Quaternion<T> b) noexcept {
		const auto start = unitGlm(a);
		auto end = unitGlm(b);
		if (glm::dot(start, end) < T{0}) {
			end = -end;
		}
		const auto difference = start - end;
		const auto sum = start + end;
		const T chord =
		    length(Vector<T, 4>{difference.x, difference.y, difference.z, difference.w});
		const T oppositeChord = length(Vector<T, 4>{sum.x, sum.y, sum.z, sum.w});
		return BasicRadians<T>{T{4} * atan2(chord, oppositeChord)};
	}

#define LADYBYTE_INSTANTIATE_QUATERNION(T)                                                         \
	template struct Quaternion<T>;                                                                 \
	template Quaternion<T> operator*(Quaternion<T>, Quaternion<T>) noexcept;                       \
	template Quaternion<T> inverse(Quaternion<T>) noexcept;                                        \
	template Quaternion<T> normalize(Quaternion<T>) noexcept;                                      \
	template Vector<T, 3> rotate(Quaternion<T>, Vector<T, 3>) noexcept;                            \
	template Quaternion<T> nlerp(Quaternion<T>, Quaternion<T>, T) noexcept;                        \
	template Quaternion<T> slerp(Quaternion<T>, Quaternion<T>, T) noexcept;                        \
	template BasicRadians<T> angularDistance(Quaternion<T>, Quaternion<T>) noexcept;

	LADYBYTE_INSTANTIATE_QUATERNION(float)
	LADYBYTE_INSTANTIATE_QUATERNION(double)

#undef LADYBYTE_INSTANTIATE_QUATERNION

}  // namespace ladybyte::math
