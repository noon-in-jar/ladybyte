/// @file
/// @brief Platform event collection and consumption contracts.
#pragma once

#include <ladybyte/platform/events.h>

namespace ladybyte::platform {
	/// @brief Ownership of native event-loop execution.
	enum class EventLoopMode {
		Manual,         ///< Ladybyte drives the native event pump.
		NativeManaged,  ///< The host drives native event collection.
	};

	/// @brief Outcome of a platform event-loop operation.
	enum class EventLoopResult {
		Succeeded,       ///< Activity was processed or a wake was received.
		TimedOut,        ///< The wait deadline expired.
		Interrupted,     ///< The host interrupted the wait.
		Unsupported,     ///< The active backend cannot perform the operation.
		NotInitialized,  ///< No active session is available.
		WrongThread,     ///< The caller does not own the platform thread.
		Failed,          ///< Backend failure, invalid argument or reentrant operation.
		Overflow         ///< At least one publication failed since the last check.
	};

	/// @brief Select the single consumer of a Context event stream.
	enum class EventDispatchMode {
		Manual,    ///< The caller dequeues individual events.
		Callback,  ///< The dispatcher invokes registered callbacks.
	};

	/// @brief All specified fields must match. Empty filters match every event.
	struct EventFilter {
		std::optional<EventScope> scope;  ///< Primary routing destination to match.
		std::optional<EventType> type;    ///< Payload kind to match.
		std::optional<WindowId> window;   ///< Window identity to match.
		std::optional<DeviceId> device;   ///< Device identity to match.

		/// @param event Event whose metadata and type are checked.
		/// @return Whether this filter selects the supplied event.
		[[nodiscard]] bool matches(const Event& event) const noexcept;
	};

	/// @brief Receives a borrowed event valid for the duration of the call.
	using EventCallback = void (*)(const Event&, void*);

	namespace detail {
		struct EventListener;
	}

	/// @brief Move-only registration. Reset and destruction deactivate it.
	/// @details Manage a live token on its event thread. Tokens may outlive
	/// the Context, which invalidates every registration during shutdown.
	class EventSubscription {
	public:
		/// @brief Create an empty subscription token.
		EventSubscription() noexcept = default;

		/// @brief Remove the owned callback registration.
		~EventSubscription() {
			reset();
		}

		/// @brief Take ownership of a callback registration.
		EventSubscription(EventSubscription&&) noexcept = default;
		/// @brief Replace the current callback registration.
		/// @param other Token whose registration transfers to this token.
		/// @return This token after the transfer.
		EventSubscription& operator=(EventSubscription&& other) noexcept;
		/// @brief Callback registrations have exclusive token ownership.
		EventSubscription(const EventSubscription&) = delete;
		/// @brief Callback registration tokens cannot be copied.
		EventSubscription& operator=(const EventSubscription&) = delete;

		/// @return True while the registration and its Context are active.
		[[nodiscard]] bool valid() const noexcept {
			return !listener_.expired();
		}

		/// @brief Deactivate immediately, including during a callback.
		void reset() noexcept;

	private:
		friend class Context;
		std::weak_ptr<detail::EventListener> listener_;
	};

	/// @brief Atomic queue snapshot with consumption and publication totals.
	struct EventQueueStatistics {
		u64 collected{};       ///< Accepted publications, including merges.
		u64 dispatched{};      ///< Events removed by either consumption mode.
		u64 coalesced{};       ///< Publications merged into a pending event.
		u64 dropped{};         ///< Number of rejected publications.
		core::Size pending{};  ///< Current queue depth.
		u64 peakPending{};     ///< Largest observed queue depth.
	};

	/// @brief Event-loop operations available in the active session.
	struct EventLoopCapabilities {
		EventLoopMode mode{};    ///< Ownership of the native event pump.
		bool blockingWait{};     ///< An untimed blocking wait is available.
		bool timedWait{};        ///< A bounded wait is available.
		bool crossThreadWake{};  ///< A worker can wake the event thread.
	};
}  // namespace ladybyte::platform
