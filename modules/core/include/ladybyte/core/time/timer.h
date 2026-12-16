/// @file
/// @brief A countdown measured against the monotonic clock.
#pragma once

#include <ladybyte/core/time/stopwatch.h>

#include <algorithm>

namespace ladybyte::core::time {
	class Timer {
		Nanoseconds limit;
		Stopwatch stopwatch;
		bool started{};

	public:
		/// @brief Construct an idle timer. Negative durations are treated as
		/// zero.
		explicit Timer(Nanoseconds duration) noexcept
		    : limit(std::max(duration, Nanoseconds::zero())) {}

		/// @brief Begin an idle timer. Use resume() to continue a paused timer.
		void start() noexcept {
			if (!started) {
				restart();
			}
		}

		/// @brief Return to the idle state with the full duration remaining.
		void reset() noexcept {
			stopwatch.reset();
			started = false;
		}

		/// @brief Start a fresh countdown for the full duration.
		void restart() noexcept {
			stopwatch.restart();
			started = true;
		}

		/// @brief Suspend an active countdown, preserving elapsed time.
		void pause() noexcept {
			stopwatch.stop();
		}

		/// @brief Continue a previously started countdown that has time left.
		void resume() noexcept {
			if (started && !expired()) {
				stopwatch.start();
			}
		}

		/// @brief Check whether the countdown has reached zero since starting.
		[[nodiscard]] bool expired() const noexcept {
			return started && elapsed() == limit;
		}

		[[nodiscard]] bool running() const noexcept {
			return stopwatch.running() && !expired();
		}

		[[nodiscard]] Nanoseconds duration() const noexcept {
			return limit;
		}

		[[nodiscard]] Nanoseconds remaining() const noexcept {
			return limit - elapsed();
		}

		/// @brief Return elapsed countdown time, capped at the duration.
		[[nodiscard]] Nanoseconds elapsed() const noexcept {
			return std::min(stopwatch.elapsed(), limit);
		}
	};
}  // namespace ladybyte::core::time
