/// @file
/// @brief A display tracked by a platform context.
#pragma once

#include <ladybyte/platform/identity.h>

#include <vector>

namespace ladybyte::platform {
	/// @brief Outcome of a connected-display snapshot query.
	enum class DisplayEnumerationStatus {
		Succeeded,      ///< Snapshot is valid, including an empty display list.
		Unsupported,    ///< The active backend cannot enumerate displays.
		Failed,         ///< The backend could not produce a coherent snapshot.
		WrongThread,    ///< Query was made outside the platform thread.
		NotInitialized  ///< The Context has no active platform session.
	};

	/// @brief Value-owned snapshot of connected display identities.
	struct DisplayEnumeration {
		/// @brief Query outcome; Succeeded with an empty list means no
		/// displays.
		DisplayEnumerationStatus status{DisplayEnumerationStatus::Unsupported};
		std::vector<DisplayId> displays;
	};

	/// @brief Primary display query. Succeeded with an invalid ID means no
	/// primary is defined.
	struct PrimaryDisplay {
		DisplayEnumerationStatus status{DisplayEnumerationStatus::Unsupported};
		DisplayId display{};
	};

	class Context;

	/// @brief A borrowed record for a connected display.
	class Display final {
	public:
		/// @return The runtime identity assigned to this display connection.
		[[nodiscard]] DisplayId id() const noexcept {
			return id_;
		}

		/// @brief Display records stay with the owning Context.
		Display(const Display&) = delete;
		/// @brief Display records cannot be assigned.
		Display& operator=(const Display&) = delete;

	private:
		friend class Context;

		explicit Display(DisplayId id) noexcept
		    : id_(id) {}

		DisplayId id_;
	};
}  // namespace ladybyte::platform
