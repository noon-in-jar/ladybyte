#pragma once

#include <ladybyte/core/types.h>
#include <ladybyte/platform/identity.h>

#include <string>
#include <vector>

namespace ladybyte::platform::detail {

/// @brief Native display information reported by a backend.
struct NativeDisplayDescriptor {
  /// @brief Backend-specific display identity.
  core::u64 nativeId{};

  /// @brief Human-readable UTF-8 display name.
  std::string name{};
};

/// @brief Shared state of a platform-managed display.
struct DisplayState {
  /// @brief Ladybyte resource identity.
  DisplayId id{};

  /// @brief Human-readable UTF-8 display name.
  std::string name{};

  /// @brief Whether the display remains connected.
  bool connected{false};
};

core::u64 desktopPrimaryDisplay();

/// @brief Enumerates native desktop display descriptors.
[[nodiscard]]
std::vector<NativeDisplayDescriptor> desktopDisplayDescriptors();

} // namespace ladybyte::platform::detail
