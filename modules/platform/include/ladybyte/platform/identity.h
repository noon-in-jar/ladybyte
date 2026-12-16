/// @file
/// @brief Runtime identities for platform resources.
#pragma once

#include <ladybyte/core/types.h>

#include <compare>
#include <functional>

namespace ladybyte::platform {
	/// @brief A typed runtime identity with zero reserved for the invalid
	/// value.
	/// @tparam Tag Distinct marker for the resource domain.
	template <typename Tag>
	struct ResourceId {
		/// @brief Unsigned storage type for the identity.
		using ValueType = core::u64;
		/// @brief Runtime value. Constructing a value does not register a
		/// resource.
		ValueType value{};

		/// @brief Test whether the value is nonzero. This does not test
		/// liveness.
		/// @return True when the numeric representation is nonzero.
		[[nodiscard]] constexpr bool valid() const noexcept {
			return value != 0;
		}

		/// @brief Test structural validity.
		/// @return True when the numeric representation is nonzero.
		[[nodiscard]] constexpr explicit operator bool() const noexcept {
			return valid();
		}

		/// @brief Compare identities of the same type.
		/// @return The ordering of the numeric identity values.
		constexpr auto operator<=>(const ResourceId&) const noexcept = default;
	};

	/// @brief Logical application window identity.
	using WindowId = ResourceId<struct WindowTag>;
	/// @brief Connected display identity.
	using DisplayId = ResourceId<struct DisplayTag>;
	/// @brief Presentation surface instance identity.
	using SurfaceId = ResourceId<struct SurfaceTag>;
	/// @brief Physical input device identity.
	using DeviceId = ResourceId<struct DeviceTag>;
	/// @brief Reserved identity for future managed cursors.
	using CursorId = ResourceId<struct CursorTag>;
	/// @brief Reserved gamepad identity. Current input events use DeviceId.
	using GamepadId = ResourceId<struct GamepadTag>;
	/// @brief Active touch contact identity.
	using TouchId = ResourceId<struct TouchTag>;
}  // namespace ladybyte::platform

/// @brief Standard hashing for typed platform identities.
template <typename Tag>
struct std::hash<ladybyte::platform::ResourceId<Tag>> {
	/// @brief Hash the identity's numeric value.
	size_t operator()(ladybyte::platform::ResourceId<Tag> id) const noexcept {
		return hash<ladybyte::core::u64>{}(id.value);
	}
};
