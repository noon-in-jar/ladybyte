/// @file
/// @brief A bounded or unbounded FIFO shared by producers and consumers.
#pragma once

#include <ladybyte/core/concurrency/detail/blocking.h>
#include <ladybyte/core/types.h>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>

namespace ladybyte::core::concurrency {
	template <typename T>
	class ConcurrentQueue {
		mutable std::mutex mutex;
		std::condition_variable available;
		std::deque<T> items;
		const Size capacity;
		bool stopped{};

		std::optional<T> popFront() {
			if (items.empty()) {
				return {};
			}
			std::optional<T> value(std::in_place, std::move_if_noexcept(items.front()));
			items.pop_front();
			return value;
		}

	public:
		/// @brief A capacity of zero allows unlimited growth.
		explicit ConcurrentQueue(Size capacity = 0)
		    : capacity(capacity) {}

		/// @brief Return false if the queue is full or closed.
		bool push(T value) {
			{
				std::lock_guard lock(mutex);
				if (stopped || (capacity && items.size() >= capacity)) {
					return false;
				}
				items.push_back(std::move_if_noexcept(value));
			}
			available.notify_one();
			return true;
		}

		std::optional<T> tryPop() {
			std::lock_guard lock(mutex);
			return popFront();
		}

		/// @brief Wait for an item or return empty after close and drain.
		/// @details On a thread that cannot block, use tryPop() to poll.
		std::optional<T> waitPop() {
			std::unique_lock lock(mutex);
			if (!stopped && items.empty()) {
				detail::requireBlockingAllowed();
				available.wait(lock, [&] {
					return stopped || !items.empty();
				});
			}
			return popFront();
		}

		void close() {
			{
				std::lock_guard lock(mutex);
				stopped = true;
			}
			available.notify_all();
		}

		[[nodiscard]] bool closed() const {
			std::lock_guard lock(mutex);
			return stopped;
		}

		[[nodiscard]] bool empty() const {
			return size() == 0;
		}

		[[nodiscard]] Size size() const {
			std::lock_guard lock(mutex);
			return items.size();
		}
	};
}  // namespace ladybyte::core::concurrency
