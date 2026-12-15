#pragma once
#include <ladybyte/platform/window.h>

namespace ladybyte::platform {
	namespace detail {
		struct Waiter;
	}

	/// @brief Bridge one queue and its windows to a native blocking wait.
	/// @note Create and wait on the window owner thread. The queue must
	/// outlive the bridge. Use one bridge per queue.
	class EventWaiter {
	  public:
		/// @brief Connect the queue to this native wait bridge.
		/// @param queue Borrowed queue that publishes wake notifications.
		explicit EventWaiter(EventQueue &queue);
		/// @brief Detach the wake target from the queue.
		~EventWaiter();
		/// @brief A bridge has exclusive responsibility for its wake registration.
		EventWaiter(const EventWaiter &) = delete;
		/// @brief A bridge cannot take over another wake registration.
		EventWaiter &operator=(const EventWaiter &) = delete;
		/// @brief Check whether the native wait bridge was initialized.
		/// @return True when the bridge can wait for native activity.
		explicit operator bool() const noexcept { return bool(waiter_); }

		/// @brief Wait for native activity, queue publication or timeout.
		/// @pre Windows are live native windows bound to the bridge's queue.
		/// @param timeout Maximum duration of the wait.
		/// @param windows Borrowed native windows to monitor.
		/// @return True on activity or timeout, false if the wait fails.
		bool wait(Nanoseconds timeout, std::span<Window *const> windows);

	  private:
		EventQueue &queue_;
		std::shared_ptr<detail::Waiter> waiter_;
	};

	/// @brief Own a host callback registration. Destruction cancels it.
	struct FrameDriver {
		/// @brief Cancel the registered host callback.
		virtual ~FrameDriver() = default;
	};

	/// @brief Register a frame callback on the host thread.
	/// @param callback Function that returns false to stop receiving frames.
	/// @return The owned registration, or null if registration is unavailable.
	std::unique_ptr<FrameDriver> scheduleFrames(std::function<bool()> callback);
}
