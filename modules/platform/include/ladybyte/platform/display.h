/// @file
/// @brief A display tracked by a platform context.
#pragma once

#include <ladybyte/platform/identity.h>

#include <memory>
#include <string>
#include <vector>

namespace ladybyte::platform {
/// @brief Outcome of a connected-display snapshot query.
enum class DisplayEnumerationStatus {
  Succeeded,     ///< Snapshot is valid, including an empty display list.
  Unsupported,   ///< The active backend cannot enumerate displays.
  Failed,        ///< The backend could not produce a coherent snapshot.
  WrongThread,   ///< Query was made outside the platform thread.
  NotInitialized ///< The Context has no active platform session.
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

namespace detail {
struct DisplayState;
}

class Context;

/// @brief A borrowed record for a connected display.
class Display final {
public:
  Display() noexcept = default;

  /// @brief Display records stay with the owning Context.
  Display(const Display &) = delete;
  Display(Display &&) noexcept = default;

  /// @brief Display records cannot be assigned.
  Display &operator=(const Display &) = delete;

  /// @return The runtime identity assigned to this display connection.
  [[nodiscard]]
  DisplayId id() const noexcept;

  /// @brief Human-readable UTF-8 name, empty if unavailable.
  /// @return name of the display.
  [[nodiscard]]
  std::string name() const;

  /// @brief Whether a human-readable name is available.
  /// @return true if name exists.
  [[nodiscard]]
  bool hasName() const noexcept;

  /// @brief Whether this display identity is still valid.
  /// @return true if it is still connected.
  [[nodiscard]]
  bool isConnected() const noexcept;

  /// @brief Checks whether this represents a connected display.
  [[nodiscard]]
  explicit operator bool() const noexcept;

  /// @brief Compares two display identities.
  [[nodiscard]]
  bool operator==(const Display &other) const noexcept;

private:
  friend class Context;
  explicit Display(DisplayId id, std::string name = {});
  explicit Display(std::shared_ptr<detail::DisplayState> state) noexcept;
  std::shared_ptr<detail::DisplayState> state_{};
};
} // namespace ladybyte::platform
