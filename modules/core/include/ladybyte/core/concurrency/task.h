/// @file
/// @brief Future-backed handle for an executor result.
#pragma once

#include <ladybyte/core/concurrency/detail/blocking.h>
#include <ladybyte/core/time/clock.h>

#include <future>
#include <utility>

namespace ladybyte::core::concurrency {
	class ThreadPool;

	template <typename T>
	class Task {
		friend class ThreadPool;
		std::future<T> future;

		explicit Task(std::future<T> value) noexcept
		    : future(std::move(value)) {}

	public:
		Task(Task&&) noexcept = default;
		Task& operator=(Task&&) noexcept = default;

		/// @brief An empty or consumed task has no result to report.
		[[nodiscard]] bool ready() const {
			return future.valid() &&
			       future.wait_for(time::Nanoseconds::zero()) == std::future_status::ready;
		}

		void wait() const {
			if (!future.valid()) {
				throw std::future_error(std::future_errc::no_state);
			}
			if (!ready()) {
				detail::requireBlockingAllowed();
				future.wait();
			}
		}

		[[nodiscard]] bool waitFor(time::Nanoseconds timeout) const {
			if (ready()) {
				return true;
			}
			if (!future.valid() || timeout <= time::Nanoseconds::zero() ||
			    !detail::blockingAllowed()) {
				return false;
			}
			if (timeout == time::Nanoseconds::max()) {
				future.wait();
				return true;
			}
			return future.wait_for(timeout) == std::future_status::ready;
		}

		/// @brief Consume the result or rethrow the callable's exception.
		/// @details Cancelling a queued job reports
		/// std::future_errc::broken_promise.
		T get() {
			wait();
			return future.get();
		}
	};
}  // namespace ladybyte::core::concurrency
