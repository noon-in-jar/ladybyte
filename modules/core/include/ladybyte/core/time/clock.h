/// @file
/// @brief Monotonic time for measurements and wall time for timestamps.
#pragma once

#include <chrono>
#include <ladybyte/core/types.h>

namespace ladybyte::core::time {
	using Nanoseconds  = std::chrono::nanoseconds;
	using Microseconds = std::chrono::microseconds;
	using Milliseconds = std::chrono::milliseconds;
	using Seconds	   = std::chrono::duration<f64>;

	using Clock		= std::chrono::steady_clock;
	using WallClock = std::chrono::system_clock;
	using TimePoint = Clock::time_point;

	/// @brief Read the monotonic clock for measuring elapsed time.
	[[nodiscard]] inline TimePoint now() noexcept {
		return Clock::now();
	}

	/// @brief Read the system clock for dates and timestamps.
	[[nodiscard]] inline WallClock::time_point wallNow() noexcept {
		return WallClock::now();
	}
} // namespace ladybyte::core::time
