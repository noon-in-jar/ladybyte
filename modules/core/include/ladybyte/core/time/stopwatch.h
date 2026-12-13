/// @file
/// @brief Accumulated elapsed time measured with the monotonic clock.
#pragma once

#include <ladybyte/core/time/clock.h>

namespace ladybyte::core::time {
	class Stopwatch {
		TimePoint	startedAt{};
		Nanoseconds accumulated{};
		bool		active{};

	  public:
		/// @brief Start measuring, keeping any previously accumulated time.
		void start() noexcept {
			if (!active) {
				startedAt = now();
				active	  = true;
			}
		}

		/// @brief Stop measuring and retain the elapsed time.
		void stop() noexcept {
			accumulated = elapsed();
			active		= false;
		}

		/// @brief Clear the elapsed time and leave the stopwatch stopped.
		void reset() noexcept {
			accumulated = Nanoseconds::zero();
			active		= false;
		}

		/// @brief Clear the elapsed time and start measuring immediately.
		void restart() noexcept {
			reset();
			start();
		}

		[[nodiscard]] Nanoseconds elapsed() const noexcept {
			if (!active)
				return accumulated;
			return accumulated +
				   std::chrono::duration_cast<Nanoseconds>(now() - startedAt);
		}

		[[nodiscard]] bool running() const noexcept {
			return active;
		}
	};
} // namespace ladybyte::core::time
