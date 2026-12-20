#pragma once

#include <expected>

/// Shared result, geometry and event types.
namespace ladybyte::core {
  /// Operation outcome.
  /// @tparam T Success value or void.
  /// @tparam E Error payload available on failure.
  template<typename T, typename E>
  using Result = std::expected<T, E>;
}
