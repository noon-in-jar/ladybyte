/// @file
/// @brief A display tracked by a platform context.
#pragma once

#include <ladybyte/platform/identity.h>

namespace ladybyte::platform {
	class Context;

	/// @brief A borrowed record for a connected display.
	class Display final {
	  public:
		/// @return The runtime identity assigned to this display connection.
		[[nodiscard]] DisplayId id() const noexcept {
			return id_;
		}

		/// @brief Display records stay with the owning Context.
		Display(const Display &) = delete;
		/// @brief Display records cannot be assigned.
		Display &operator=(const Display &) = delete;

	  private:
		friend class Context;
		explicit Display(DisplayId id) noexcept : id_(id) {
		}
		DisplayId id_;
	};
} // namespace ladybyte::platform
