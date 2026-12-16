/// @file
/// @brief Concurrent event publication and native wake integration.
#pragma once

#include <ladybyte/core/events/event.h>

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace ladybyte::core::events {
	/// @brief Result of one publication attempt. Only published and merged
	/// succeed.
	enum class Publication {
		/// @brief Appended a new queue entry.
		Published,
		/// @brief Combined the event with the last pending entry.
		Merged,
		/// @brief Capacity reached without a compatible merge.
		Full,
		/// @brief Queue shutdown prevents further publication.
		Closed,
		/// @brief Storage allocation failed.
		NoMemory,
		// Transitional spellings.
		published = Published,
		merged = Merged,
		full = Full,
		closed = Closed,
		noMemory = NoMemory,
	};

	/// @brief Cumulative counts and peak queued event count since construction.
	struct QueueStats {
		/// @brief Total publication attempts.
		u64 received{};
		/// @brief Successful publications including merges.
		u64 published{};
		/// @brief Publications combined with the queue tail.
		u64 merged{};
		/// @brief Failed publication attempts.
		u64 rejected{};
		/// @brief Largest number of pending events.
		u64 peak{};
		/// @brief Events removed by pop or take.
		u64 consumed{};
		/// @brief Entries present when statistics were sampled.
		Size pending{};
	};

	/// @brief Thread-safe bridge from a producer to a native wait primitive.
	struct WakeTarget {
		/// @brief Release resources after all outstanding notifications finish.
		virtual ~WakeTarget() = default;
		/// @brief Interrupt a pending wait or retain a signal for the next
		/// wait.
		virtual void wake() noexcept = 0;
	};

	/// @brief Thread-safe FIFO. Keep the queue alive until all callers finish.
	template <typename EventType>
	class EventQueue final {
	public:
		/// @brief Update the incoming event and return true to replace the
		/// tail.
		/// @details Runs under the queue lock and must not call into this
		/// queue.
		using Coalescer = std::function<bool(const EventType&, EventType&)>;

		/// @brief Zero capacity allows unlimited growth.
		/// @details Resource must outlive the queue and batches returned by
		/// take. Use a thread-safe resource if batches and queue access
		/// overlap.
		explicit EventQueue(Size capacity = 0,
		                    std::pmr::memory_resource* resource = std::pmr::get_default_resource())
		    : events(resource),
		      limit(capacity) {}

		/// @brief Configure tail replacement for events with nonthrowing move
		/// assignment.
		EventQueue(Size capacity, std::pmr::memory_resource* resource, Coalescer coalesce)
		    requires std::is_nothrow_move_assignable_v<EventType>
		    : events(resource),
		      limit(capacity),
		      coalesce(std::move(coalesce)) {}

		/// @brief Reserve entries above the ordinary limit for priority events.
		/// @details The predicate runs under the publication lock and must not
		/// call this queue. A zero capacity remains unlimited.
		using Priority = bool (*)(const EventType&) noexcept;

		EventQueue(Size capacity, Size reserve, Priority priority)
		    : events(std::pmr::get_default_resource()),
		      limit(capacity),
		      reserved(std::min(reserve, capacity)),
		      priority(priority) {}

		/// @brief Publish and stamp compatible metadata in publication order.
		Publication publish(EventType event) {
			std::unique_lock lock(mutex);
			++counters.received;
			if (stopped) {
				++counters.rejected;
				return Publication::Closed;
			}

			bool merged = false;
			try {
				if (coalesce && !events.empty()) {
					merged = coalesce(events.back(), event);
				}
				if (!merged && limit &&
				    (events.size() >= limit || (reserved && events.size() >= limit - reserved &&
				                                (!priority || !priority(event))))) {
					++counters.rejected;
					return Publication::Full;
				}
				if constexpr (requires { event.metadata.sequence = next; }) {
					event.metadata.sequence = next + 1;
				}
				if constexpr (requires {
					              event.metadata.timestamp == time::TimePoint{};
					              event.metadata.timestamp = time::now();
				              }) {
					if (event.metadata.timestamp == time::TimePoint{}) {
						event.metadata.timestamp = time::now();
					}
				}

				if constexpr (std::is_nothrow_move_assignable_v<EventType>) {
					if (merged) {
						events.back() = std::move(event);
					}
				}
				if (!merged) {
					events.push_back(std::move(event));
				}
			} catch (const std::bad_alloc&) {
				++counters.rejected;
				return Publication::NoMemory;
			}
			++next;
			++counters.published;
			if (merged) {
				++counters.merged;
			}
			counters.peak = std::max<u64>(counters.peak, events.size());
			auto notify = target;
			lock.unlock();
			ready.notify_one();
			if (notify) {
				notify->wake();
			}
			return merged ? Publication::Merged : Publication::Published;
		}

		std::optional<EventType> pop() {
			std::lock_guard lock(mutex);
			if (events.empty()) {
				return {};
			}
			std::optional<EventType> event(std::in_place, std::move(events.front()));
			events.pop_front();
			++counters.consumed;
			return event;
		}

		std::pmr::vector<EventType> take(Size maximum = std::numeric_limits<Size>::max()) {
			std::lock_guard lock(mutex);
			std::pmr::vector<EventType> batch(events.get_allocator().resource());
			auto count = std::min(maximum, events.size());
			batch.reserve(count);
			counters.consumed += count;
			while (count--) {
				batch.push_back(std::move(events.front()));
				events.pop_front();
			}
			return batch;
		}

		/// @brief Copy the front entry without removing it.
		[[nodiscard]] std::optional<EventType> peek() const {
			std::lock_guard lock(mutex);
			if (events.empty()) {
				return {};
			}
			return events.front();
		}

		/// @brief Discard pending events, keeping statistics and sequence
		/// numbers.
		void clear() {
			std::lock_guard lock(mutex);
			events.clear();
		}

		[[nodiscard]] bool empty() const {
			return size() == 0;
		}

		[[nodiscard]] Size size() const {
			std::lock_guard lock(mutex);
			return events.size();
		}

		[[nodiscard]] QueueStats stats() const {
			std::lock_guard lock(mutex);
			auto snapshot = counters;
			snapshot.pending = events.size();
			return snapshot;
		}

		[[nodiscard]] bool closed() const {
			std::lock_guard lock(mutex);
			return stopped;
		}

		/// @brief Attach or detach a native wake bridge.
		/// @details A concurrent notification can still reach the previous
		/// target.
		void setWakeTarget(std::shared_ptr<WakeTarget> value) {
			std::lock_guard lock(mutex);
			target.swap(value);
		}

		/// @brief Signal waiters and the native bridge without publishing.
		void wake() noexcept {
			std::unique_lock lock(mutex);
			signaled = true;
			auto notify = target;
			lock.unlock();
			ready.notify_all();
			if (notify) {
				notify->wake();
			}
		}

		/// @brief Wait for an event, an explicit wake or shutdown.
		/// @return False on timeout or a closed, empty queue.
		bool wait(time::Nanoseconds timeout) {
			std::unique_lock lock(mutex);
			auto predicate = [&] {
				return stopped || signaled || !events.empty();
			};
			if (timeout == time::Nanoseconds::max()) {
				ready.wait(lock, predicate);
			} else {
				const auto now = time::now();
				const auto remaining =
				    std::chrono::duration_cast<time::Nanoseconds>(time::TimePoint::max() - now);
				const auto deadline = now + std::clamp(timeout, time::Nanoseconds{}, remaining);
				if (!ready.wait_until(lock, deadline, predicate)) {
					return false;
				}
			}
			signaled = false;
			return !stopped || !events.empty();
		}

		/// @brief Stop publication and wake waiters. Pending events remain
		/// readable.
		void shutdown() {
			{
				std::lock_guard lock(mutex);
				stopped = true;
			}
			wake();
		}

	private:
		mutable std::mutex mutex;
		std::condition_variable ready;
		std::pmr::deque<EventType> events;
		const Size limit;
		const Coalescer coalesce;
		const Size reserved{};
		const Priority priority{};
		bool stopped{}, signaled{};
		u64 next{};
		QueueStats counters;
		std::shared_ptr<WakeTarget> target;
	};
}  // namespace ladybyte::core::events
