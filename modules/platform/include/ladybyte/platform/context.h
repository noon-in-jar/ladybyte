#pragma once
#include <ladybyte/platform/capabilities.h>
#include <ladybyte/platform/display.h>
#include <ladybyte/platform/event_loop.h>

#include <atomic>
#include <memory>
#include <optional>
#include <span>
#include <thread>

namespace ladybyte::platform {
	class Window;
	enum class WindowBackend;

	namespace detail {
		class ContextBorrower;
		struct LinuxConnection;
		struct Surface;
	}  // namespace detail

	/// @brief Own the process's platform backend session.
	/// @warning Destroy on the platform main thread after all borrowers, even
	/// when initialization failed or borrowers have already released resources.
	class Context final {
	public:
		/// @brief Initialize the backend. Check is_initialized() before use.
		Context() noexcept;
		/// @brief Release the backend session and allow another context to
		/// start.
		~Context() noexcept;

		/// @brief A platform session has one owner.
		Context(const Context&) = delete;
		/// @brief Platform ownership cannot be copied.
		Context& operator=(const Context&) = delete;
		/// @brief Borrowers rely on the context address.
		Context(Context&&) = delete;
		/// @brief Platform ownership cannot be transferred.
		Context& operator=(Context&&) = delete;

		/// @return False if startup failed or another context is active.
		[[nodiscard]] bool is_initialized() const noexcept {
			return initialized;
		}

		/// @return Whether the caller is on the platform thread. On backends
		/// without a prescribed main thread, this is the construction thread.
		[[nodiscard]] bool is_main_thread() const noexcept;

		/// @brief Query cached platform support on the platform thread.
		/// @param capability Capability to query.
		/// @return Support and prerequisites for the requested capability.
		[[nodiscard]] CapabilityInfo get_capability(PlatformCapability capability) const noexcept {
			return capabilitySnapshot.get(capability);
		}

		/// @param capability Capability to query.
		/// @return Whether at least partial platform support is available.
		[[nodiscard]] bool supports(PlatformCapability capability) const noexcept {
			return capabilitySnapshot.supports(capability);
		}

		/// @param capability Capability to query.
		/// @return Whether the platform support level is Supported.
		[[nodiscard]] bool fully_supports(PlatformCapability capability) const noexcept {
			return capabilitySnapshot.fully_supports(capability);
		}

		/// @return A copy of the current platform capability information.
		[[nodiscard]] PlatformCapabilitySnapshot get_capabilities() const noexcept {
			return capabilitySnapshot;
		}

		/// @return Potential support from compiled paths, without runtime
		/// probing.
		[[nodiscard]] static PlatformCapabilitySnapshot compiled_capabilities() noexcept;

		/// @brief Borrow the live window with this identity on the platform
		/// thread.
		/// @param id Identity to resolve.
		/// @return Null for invalid, unknown or retired identities, or
		/// off-thread calls.
		/// @warning The pointer is valid only until the window closes.
		[[nodiscard]] Window* findWindow(WindowId id) noexcept;
		/// @brief Borrow a read-only live window under the same rules as
		/// findWindow().
		/// @param id Identity to resolve.
		/// @return A borrowed const pointer, or null if lookup fails.
		[[nodiscard]] const Window* findWindow(WindowId id) const noexcept;
		/// @brief Check whether the identity resolves on the platform thread.
		/// @param id Window identity to check.
		/// @return True when the window is open.
		[[nodiscard]] bool hasWindow(WindowId id) const noexcept;

		/// @brief Borrow a connected display on the platform thread until
		/// disconnection.
		/// @param id Display identity to resolve.
		/// @return Null for invalid, unknown or retired identities, or
		/// off-thread calls.
		[[nodiscard]] const Display* findDisplay(DisplayId id) const noexcept;
		/// @brief Check whether the display identity resolves on the platform
		/// thread.
		/// @param id Display identity to check.
		/// @return True when the display is connected.
		[[nodiscard]] bool hasDisplay(DisplayId id) const noexcept;
		/// @brief Return a coherent snapshot of connected display identities.
		/// @return Succeeded with an empty list when no displays are connected,
		/// Unsupported when enumeration is unavailable, Failed when the native
		/// snapshot could not be collected, or WrongThread/NotInitialized when
		/// the query cannot run.
		[[nodiscard]] DisplayEnumeration enumerateDisplays();
		/// @brief Refresh and query the primary display, or read the committed
		/// value in subscribers.
		[[nodiscard]] PrimaryDisplay primaryDisplay();

		/// @brief Borrow the owner of a live presentation instance on the
		/// platform thread.
		/// @param id Presentation identity to resolve.
		/// @return Null for invalid, unknown or retired identities, or
		/// off-thread calls.
		/// @warning The pointer is valid only until the window closes. Compare
		/// Window::surfaceId() for the identity in the last dispatched state.
		[[nodiscard]] const Window* findSurfaceWindow(SurfaceId id) const noexcept;
		/// @brief Check whether the presentation instance is currently live.
		/// @param id Presentation identity to check.
		/// @return True when a live window owns the instance.
		[[nodiscard]] bool hasSurface(SurfaceId id) const noexcept;

		/// @brief Collect native events across the session without dispatching
		/// subscribers. Call on the platform thread.
		/// @return Collection status, including queue overflow or backend
		/// failure.
		[[nodiscard]] EventLoopResult pollEvents();
		/// @brief Wait for native activity, a queued event or explicit wake.
		/// @return Wait status or Unsupported on a native-managed loop.
		[[nodiscard]] EventLoopResult waitEvents();
		/// @brief Wait up to seconds for activity. Zero polls, negative and
		/// non-finite durations fail. Host-owned loops cannot block.
		/// @param seconds Maximum wait duration in seconds.
		/// @return Wait, timeout or error status.
		[[nodiscard]] EventLoopResult waitEventsTimeout(core::f64 seconds);
		/// @brief Signal the next or current wait from any thread. Keep this
		/// Context alive until all calls have returned.
		/// @return Succeeded when a wake primitive is available.
		[[nodiscard]] EventLoopResult wakeEventLoop() noexcept;
		/// @brief Query the active backend's native loop ownership and waiting
		/// support.
		/// @return Capabilities for this session. Query on the event thread.
		[[nodiscard]] EventLoopCapabilities eventLoopCapabilities() const noexcept;
		/// @brief Check whether an event source is available in this session.
		/// @param type Normalized event kind to query.
		/// @return True when a platform or live Context window can emit this
		/// event kind. Query on the event thread.
		[[nodiscard]] bool supportsEvent(EventType type) const noexcept;

		/// @brief Get a thread-safe snapshot of the session queue counters.
		/// @return Publication and consumption totals sampled together.
		[[nodiscard]] EventQueueStatistics eventQueueStatistics() const noexcept;
		/// @return The current queue depth, accessible from any thread.
		[[nodiscard]] core::Size pendingEventCount() const noexcept;

		/// @return Whether events are ready for consumption.
		[[nodiscard]] bool hasPendingEvents() const noexcept {
			return pendingEventCount() != 0;
		}

		/// @brief Consume the oldest event in manual mode on the event thread.
		/// @param event Output, unchanged if no event was consumed.
		/// @return True if an event was consumed and its state applied.
		[[nodiscard]] bool nextEvent(Event& event);
		/// @brief Copy the oldest event without consuming or applying it.
		/// @param event Output, unchanged if no event was available.
		/// @return True when the oldest pending event was copied.
		[[nodiscard]] bool peekEvent(Event& event);

		/// @brief Register an event-thread callback. The caller owns userData.
		/// @param filter Optional routing constraints for the callback.
		/// @param callback Function invoked in registration order.
		/// @param userData Borrowed context passed to the function.
		/// @return An empty token on failure.
		[[nodiscard]] EventSubscription subscribeEvents(const EventFilter& filter,
		                                                EventCallback callback,
		                                                void* userData = nullptr);
		/// @brief Change modes on the event thread, outside callback dispatch.
		/// @param mode Consumption mode to activate.
		/// @return Succeeded when the mode was selected.
		[[nodiscard]] EventLoopResult setEventDispatchMode(EventDispatchMode mode);
		/// @return The consumption mode. Call on the event thread.
		[[nodiscard]] EventDispatchMode eventDispatchMode() const noexcept;
		/// @brief Deliver the initial queue batch in subscription order.
		/// @return Number consumed, or zero in manual mode, off-thread or
		/// during recursive dispatch.
		[[nodiscard]] core::Size dispatchEvents();

	private:
		friend class Window;
		friend class EventWaiter;
		friend struct FrameDriver;
		friend class detail::ContextBorrower;
		friend struct detail::LinuxConnection;
		friend struct detail::Surface;

		struct EventRuntime;
		std::unique_ptr<EventRuntime> events_;
		EventLoopResult waitForEvents(Nanoseconds timeout);
		void applyEvent(const Event& event);
		void publishGlobal(Payload payload,
		                   DeviceId device = {},
		                   std::optional<WindowBackend> source = {},
		                   bool authorityTransition = false);
		DisplayId syncDesktopDisplays(core::u64 current, bool& synchronized);
		bool refreshDisplaySnapshot() noexcept;
		bool refreshDisplayAuthority() noexcept;
		void notifyDisplayConfigurationChanged() noexcept;
		void registerDisplay(DisplayId id, WindowBackend backend);
		DisplayId syncDisplays(WindowBackend backend,
		                       std::span<const core::u64> native,
		                       core::u64 current,
		                       bool announceConnections = true,
		                       bool* succeeded = nullptr);
		bool isGlobalSource(const detail::Surface& source) const noexcept;
		void refresh_capabilities() noexcept;
		void connect_wayland() noexcept;
		void connect_x11() noexcept;
		PlatformCapabilitySnapshot capabilitySnapshot;

		const std::thread::id owner = std::this_thread::get_id();
		bool initialized{};
		std::atomic<unsigned> borrowers{};
		unsigned resources{};
		unsigned rawInputUsers{};
		std::unique_ptr<detail::LinuxConnection> wayland;
		std::unique_ptr<detail::LinuxConnection> x11;
	};

	namespace detail {
		// Keep the context borrowed until all other members have been
		// destroyed.
		class ContextBorrower final {
		public:
			explicit ContextBorrower(Context& context) noexcept;
			~ContextBorrower() noexcept;
			ContextBorrower(const ContextBorrower&) = delete;
			ContextBorrower& operator=(const ContextBorrower&) = delete;

		private:
			Context& context;
		};
	}  // namespace detail
}  // namespace ladybyte::platform
