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
		explicit EventWaiter(EventQueue &);
		~EventWaiter();
		EventWaiter(const EventWaiter &) = delete;
		EventWaiter &operator=(const EventWaiter &) = delete;
		explicit operator bool() const noexcept { return bool(waiter_); }

		/// @brief Wait for native activity, queue publication or timeout.
		/// @pre Windows are live native windows bound to the bridge's queue.
		bool wait(Nanoseconds, std::span<Window *const>);

	  private:
		EventQueue &queue_;
		std::shared_ptr<detail::Waiter> waiter_;
	};

	/// @brief Own a host callback registration. Destruction cancels it.
	struct FrameDriver {
		virtual ~FrameDriver() = default;
	};

	/// @brief Register on the host thread. Return false from the callback to
	/// stop. A null handle indicates unavailable host frame driving.
	std::unique_ptr<FrameDriver> scheduleFrames(std::function<bool()>);
}
