#include <ladybyte/math/transform.h>

namespace ladybyte::math {

	Mat3 Transform2D::toMatrix() const noexcept {
		auto result = rotationMatrix(rotation);
		result[0] *= scale.x();
		result[1] *= scale.y();
		result[2] = {translation.x(), translation.y(), 1.0F};
		return result;
	}

	Mat4 Transform3D::toMatrix() const noexcept {
		auto result = rotation.toMat4();
		result[0] *= scale.x();
		result[1] *= scale.y();
		result[2] *= scale.z();
		result[3] = {translation.x(), translation.y(), translation.z(), 1.0F};
		return result;
	}

	Mat3 compose(const Transform2D &a, const Transform2D &b) noexcept {
		return a.toMatrix() * b.toMatrix();
	}

	Mat4 compose(const Transform3D &a, const Transform3D &b) noexcept {
		return a.toMatrix() * b.toMatrix();
	}

	std::optional<Mat3> tryInverse(const Transform2D &transform,
								   float			  tolerance) noexcept {
		return tryInverse(transform.toMatrix(), tolerance);
	}

	std::optional<Mat4> tryInverse(const Transform3D &transform,
								   float			  tolerance) noexcept {
		return tryInverse(transform.toMatrix(), tolerance);
	}

	Vec2 transformPoint(const Transform2D &transform, Vec2 point) noexcept {
		return transform.translation + transformDirection(transform, point);
	}

	Vec3 transformPoint(const Transform3D &transform, Vec3 point) noexcept {
		return transform.translation + transformDirection(transform, point);
	}

	Vec2 transformDirection(const Transform2D &transform,
							Vec2			   direction) noexcept {
		return transformDirection(rotationMatrix(transform.rotation),
								  transform.scale * direction);
	}

	Vec3 transformDirection(const Transform3D &transform,
							Vec3			   direction) noexcept {
		return rotate(transform.rotation, transform.scale * direction);
	}

} // namespace ladybyte::math
