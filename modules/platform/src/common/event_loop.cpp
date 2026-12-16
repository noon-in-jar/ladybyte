#include <ladybyte/platform/context.h>

#include <array>
#include <cmath>
#include <detail/event_runtime.h>
#include <detail/linux/connection.h>
#include <ladybyte/core/io/logging/logger.h>
#include <vector>
#ifdef LADYBYTE_WINDOWS
#define NOMINMAX
#include <windows.h>
#undef min
#undef max
#endif

namespace ladybyte::platform {
#ifdef LADYBYTE_WINDOWS
	namespace {
		struct DisplayCollection {
			std::vector<core::u64> monitors;
			bool				   failed{};
		};
		BOOL CALLBACK collectDisplay(HMONITOR monitor, HDC, LPRECT,
									 LPARAM	  data) {
			auto &collection = *reinterpret_cast<DisplayCollection *>(data);
			try {
				collection.monitors.push_back(
					reinterpret_cast<uintptr_t>(monitor));
			} catch (...) {
				collection.failed = true;
				return FALSE;
			}
			return TRUE;
		}
	} // namespace
#endif
	namespace detail {
#ifdef LADYBYTE_MACOS
		std::vector<core::u64> desktopDisplays();
#endif
#ifdef LADYBYTE_IOS
		std::vector<core::u64> hostedDisplays();
#endif
	} // namespace detail
#ifdef LADYBYTE_MACOS
	namespace detail {
		bool desktopLoopManaged() noexcept;
	}
#endif

	namespace {
		struct ActiveOperation {
			bool &active;
			explicit ActiveOperation(bool &active) : active(active) {
				active = true;
			}
			~ActiveOperation() {
				active = false;
			}
		};
	} // namespace

	void detail::LinuxConnection::publish(Payload payload, DeviceId device) {
		if (owner)
			owner->publishGlobal(std::move(payload), device, displayBackend());
	}

	void Context::registerDisplay(DisplayId id, WindowBackend backend) {
		if (!id)
			return;
		events_->displayBackends.insert_or_assign(id, backend);
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
		if ((backend == WindowBackend::X11 ||
			 backend == WindowBackend::Wayland) &&
			(!events_->displayAuthority ||
			 *events_->displayAuthority != backend))
			return;
#endif
		if (!events_->displays.contains(id))
			events_->displays.emplace(
				id, std::unique_ptr<Display>(new Display(id)));
	}

	void Context::publishGlobal(Payload payload, DeviceId device,
								std::optional<WindowBackend> source,
								bool authorityTransition) {
		bool publish = true;
		if (const auto *connected = std::get_if<DisplayConnected>(&payload)) {
			auto backend = source;
			if (!backend) {
				const auto found =
					events_->displayBackends.find(connected->display);
				if (found != events_->displayBackends.end())
					backend = found->second;
			}
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (!authorityTransition && backend &&
				(*backend == WindowBackend::X11 ||
				 *backend == WindowBackend::Wayland) &&
				(!events_->displayAuthority ||
				 *events_->displayAuthority != *backend))
				publish = false;
#endif
			if (publish && !events_->displays.contains(connected->display))
				events_->displays.emplace(
					connected->display,
					std::unique_ptr<Display>(new Display(connected->display)));
		}
		if (const auto *disconnected =
				std::get_if<DisplayDisconnected>(&payload)) {
			auto backend = source;
			if (!backend) {
				const auto found =
					events_->displayBackends.find(disconnected->display);
				if (found != events_->displayBackends.end())
					backend = found->second;
			}
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (!authorityTransition && backend &&
				(*backend == WindowBackend::X11 ||
				 *backend == WindowBackend::Wayland))
				publish = events_->displayAuthority &&
						  *events_->displayAuthority == *backend;
#endif
			events_->displays.erase(disconnected->display);
			events_->displayBackends.erase(disconnected->display);
		}
		if (std::holds_alternative<DisplayConfigurationChanged>(payload) &&
			source) {
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (!authorityTransition && (*source == WindowBackend::X11 ||
										 *source == WindowBackend::Wayland))
				publish = events_->displayAuthority &&
						  *events_->displayAuthority == *source;
#endif
		}
		if (!publish)
			return;
		events_->queue.publish({payload, {{}, device}});
		for (auto it = events_->windows.begin(); it != events_->windows.end();
			 ++it) {
			auto *sink = it->second->surface_->sink;
			if (sink && sink != &events_->queue &&
				std::none_of(events_->windows.begin(), it,
							 [sink](const auto &entry) {
								 return entry.second->surface_->sink == sink;
							 }))
				sink->publish({payload, {{}, device}});
		}
	}

	DisplayId Context::syncDisplays(WindowBackend			   backend,
									std::span<const core::u64> native,
									core::u64 current, bool announceConnections,
									bool *succeeded) {
		if (succeeded)
			*succeeded = false;
		if (!events_ || !is_main_thread())
			return {};
		try {
			auto group = events_->nativeDisplays.find(backend);
			std::map<core::u64, DisplayId> staged =
				group == events_->nativeDisplays.end()
					? std::map<core::u64, DisplayId>{}
					: group->second;
			std::vector<DisplayId> disconnected, connected;
			for (auto it = staged.begin(); it != staged.end();) {
				if (std::ranges::find(native, it->first) != native.end()) {
					++it;
					continue;
				}
				disconnected.push_back(it->second);
				it = staged.erase(it);
			}
			for (const auto handle: native) {
				if (staged.contains(handle))
					continue;
				const auto id = detail::allocateIdentity<DisplayId>();
				if (!id)
					return {};
				staged.emplace(handle, id);
				connected.push_back(id);
			}

			auto stagedBackends = events_->displayBackends;
			for (const auto id: disconnected)
				stagedBackends.erase(id);
			for (const auto id: connected)
				stagedBackends.insert_or_assign(id, backend);

			std::unordered_map<DisplayId, std::unique_ptr<Display>>
				 stagedDisplays;
			bool expose = true;
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (backend == WindowBackend::X11 ||
				backend == WindowBackend::Wayland)
				expose = events_->displayAuthority == backend;
#endif
			if (expose) {
				for (const auto id: connected)
					stagedDisplays.emplace(
						id, std::unique_ptr<Display>(new Display(id)));
				events_->displays.reserve(events_->displays.size() +
										  stagedDisplays.size());
			}

			std::map<WindowBackend, std::map<core::u64, DisplayId>> stagedGroup;
			if (group == events_->nativeDisplays.end())
				stagedGroup.emplace(backend, std::move(staged));
			if (group == events_->nativeDisplays.end())
				events_->nativeDisplays.merge(stagedGroup);
			else
				group->second.swap(staged);
			events_->displayBackends.swap(stagedBackends);
			for (const auto id: disconnected)
				events_->displays.erase(id);
			events_->displays.merge(stagedDisplays);
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (events_->displayAuthority == backend)
				events_->displaySnapshotInitialized = true;
#else
			events_->displaySnapshotInitialized = true;
#endif

			if (announceConnections) {
				for (const auto id: disconnected)
					publishGlobal(DisplayDisconnected{id}, {}, backend);
				for (const auto id: connected)
					publishGlobal(DisplayConnected{id}, {}, backend);
			}
			const auto &known = events_->nativeDisplays.find(backend)->second;
			const auto	entry = known.find(current);
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if ((backend == WindowBackend::X11 ||
				 backend == WindowBackend::Wayland) &&
				(!events_->displayAuthority ||
				 *events_->displayAuthority != backend)) {
				if (succeeded)
					*succeeded = true;
				return {};
			}
#endif
			if (succeeded)
				*succeeded = true;
			return entry == known.end() ? DisplayId{} : entry->second;
		} catch (...) {
			return {};
		}
	}

	const Display *Context::findDisplay(DisplayId id) const noexcept {
		if (!is_main_thread() || !events_ || !id)
			return nullptr;
		const auto entry = events_->displays.find(id);
		return entry == events_->displays.end() ? nullptr : entry->second.get();
	}

	bool Context::hasDisplay(DisplayId id) const noexcept {
		return findDisplay(id) != nullptr;
	}

	bool Context::refreshDisplayAuthority() noexcept {
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
		try {
			const auto source = detail::preferredDisplaySource(
				wayland && wayland->displaySnapshotAvailable(),
				x11 && x11->displaySnapshotAvailable());
			std::optional<WindowBackend> next;
			if (source == detail::LinuxDisplaySource::Wayland)
				next = WindowBackend::Wayland;
			else if (source == detail::LinuxDisplaySource::X11)
				next = WindowBackend::X11;
			if (events_->displayAuthority == next)
				return true;

			const auto			   previous = events_->displayAuthority;
			std::vector<DisplayId> disconnected, connected;
			for (const auto &entry: events_->displays) {
				const auto id	   = entry.first;
				const auto backend = events_->displayBackends.find(id);
				if (previous && backend != events_->displayBackends.end() &&
					backend->second == *previous)
					disconnected.push_back(id);
			}

			std::map<core::u64, DisplayId> stagedNative;
			if (next) {
				const auto native = events_->nativeDisplays.find(*next);
				if (native != events_->nativeDisplays.end())
					stagedNative = native->second;
			}
			auto stagedBackends = events_->displayBackends;
			for (const auto id: disconnected)
				stagedBackends.erase(id);
			if (next) {
				const auto native = events_->nativeDisplays.find(*next);
				if (native != events_->nativeDisplays.end())
					for (const auto &[key, id]: native->second) {
						(void) key;
						stagedBackends.erase(id);
					}
			}
			std::unordered_map<DisplayId, std::unique_ptr<Display>>
				stagedDisplays;
			if (next) {
				for (auto &[native, oldId]: stagedNative) {
					(void) oldId;
					const auto id = detail::allocateIdentity<DisplayId>();
					if (!id)
						return false;
					oldId = id;
					stagedBackends.emplace(id, *next);
					stagedDisplays.emplace(
						id, std::unique_ptr<Display>(new Display(id)));
					connected.push_back(id);
				}
				events_->displays.reserve(events_->displays.size() -
										  disconnected.size() +
										  stagedDisplays.size());
			}
			std::map<WindowBackend, std::map<core::u64, DisplayId>> stagedGroup;
			auto nextNative = next ? events_->nativeDisplays.find(*next)
								   : events_->nativeDisplays.end();
			if (next && nextNative == events_->nativeDisplays.end())
				stagedGroup.emplace(*next, std::move(stagedNative));

			// All allocations are complete. Commit the public registry and
			// native identity mapping together before publishing either
			// lifecycle edge.
			if (previous)
				for (const auto id: disconnected)
					events_->displays.erase(id);
			if (next) {
				if (nextNative == events_->nativeDisplays.end())
					events_->nativeDisplays.merge(stagedGroup);
				else
					nextNative->second.swap(stagedNative);
			}
			events_->displayBackends.swap(stagedBackends);
			events_->displays.merge(stagedDisplays);
			events_->displayAuthority			= next;
			events_->displaySnapshotInitialized = true;
			for (const auto id: disconnected)
				publishGlobal(DisplayDisconnected{id}, {}, previous, true);
			for (const auto id: connected)
				publishGlobal(DisplayConnected{id}, {}, next, true);
			if (previous == WindowBackend::Wayland && wayland)
				wayland->displayIdentitiesChanged({});
			if (previous == WindowBackend::X11 && x11)
				x11->displayIdentitiesChanged({});
			if (next == WindowBackend::Wayland && wayland) {
				const auto native = events_->nativeDisplays.find(*next);
				if (native != events_->nativeDisplays.end())
					wayland->displayIdentitiesChanged(native->second);
			}
			if (next == WindowBackend::X11 && x11) {
				const auto native = events_->nativeDisplays.find(*next);
				if (native != events_->nativeDisplays.end())
					x11->displayIdentitiesChanged(native->second);
			}
			refresh_capabilities();
		} catch (...) {
			return false;
		}
#endif
		return true;
	}

	bool Context::refreshDisplaySnapshot() noexcept {
		if (!is_main_thread() || !events_ || events_->refreshingDisplays)
			return false;
		events_->refreshingDisplays = true;
		struct RefreshGuard {
			bool &active;
			~RefreshGuard() {
				active = false;
			}
		} guard{events_->refreshingDisplays};
		try {
#ifdef LADYBYTE_WINDOWS
			DisplayCollection collection;
			if (!EnumDisplayMonitors(nullptr, nullptr, collectDisplay,
									 reinterpret_cast<LPARAM>(&collection)) ||
				collection.failed)
				return false;
			bool synchronized{};
			(void) syncDisplays(WindowBackend::Win32, collection.monitors, 0,
								true, &synchronized);
			if (!synchronized)
				return false;
#elif defined(LADYBYTE_MACOS)
			const auto native = detail::desktopDisplays();
			bool	   synchronized{};
			(void) syncDisplays(WindowBackend::Cocoa, native, 0, true,
								&synchronized);
			if (!synchronized)
				return false;
#elif defined(LADYBYTE_IOS)
			const auto native = detail::hostedDisplays();
			bool	   synchronized{};
			(void) syncDisplays(WindowBackend::UIKit, native, 0, true,
								&synchronized);
			if (!synchronized)
				return false;
#elif defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			// A failed source may have recovered while the other backend
			// remains authoritative. Refresh each live source before choosing
			// authority.
			if (wayland && wayland->connectionHealthy() &&
				!wayland->displaySnapshotAvailable())
				(void) wayland->refreshDisplaySnapshot();
			if (x11 && x11->connectionHealthy() &&
				!x11->displaySnapshotAvailable())
				(void) x11->refreshDisplaySnapshot();
			// Collect through the Context guard so enumeration cannot start a
			// nested native read while another operation is collecting events.
			if (events_->collecting || events_->dispatching)
				return false;
			// Event collection may fail because an unrelated Linux connection
			// owns other platform resources. Still refresh the authoritative
			// display source independently below.
			(void) pollEvents();
			if (!refreshDisplayAuthority())
				return false;
			if (events_->displayAuthority == WindowBackend::Wayland && wayland)
				return wayland->refreshDisplaySnapshot();
			if (events_->displayAuthority == WindowBackend::X11 && x11)
				return x11->refreshDisplaySnapshot();
			// Initial collection may have failed before an authority was
			// chosen. Try available sources in the documented preference order
			// and commit authority only after one has a successful snapshot.
			const bool waylandLive = wayland && wayland->connectionHealthy();
			const bool x11Live	   = x11 && x11->connectionHealthy();
			const auto first =
				detail::preferredDisplaySource(waylandLive, x11Live);
			const auto second =
				first == detail::LinuxDisplaySource::Wayland && x11Live
					? detail::LinuxDisplaySource::X11
				: first == detail::LinuxDisplaySource::X11 && waylandLive
					? detail::LinuxDisplaySource::Wayland
					: detail::LinuxDisplaySource::None;
			for (const auto source: std::array{first, second}) {
				detail::LinuxConnection *connection =
					source == detail::LinuxDisplaySource::Wayland
						? wayland.get()
					: source == detail::LinuxDisplaySource::X11 ? x11.get()
																: nullptr;
				if (!connection || !connection->refreshDisplaySnapshot() ||
					!connection->displaySnapshotAvailable())
					continue;
				if (!refreshDisplayAuthority())
					return false;
				return events_->displayAuthority == WindowBackend::Wayland
						   ? wayland && wayland->displaySnapshotAvailable()
						   : events_->displayAuthority == WindowBackend::X11 &&
								 x11 && x11->displaySnapshotAvailable();
			}
			return false;
#elif defined(LADYBYTE_HEADLESS_ONLY)
			return true;
#else
			return false;
#endif
			return true;
		} catch (...) {
			return false;
		}
	}

	void Context::notifyDisplayConfigurationChanged() noexcept {
		if (is_main_thread() && events_)
			publishGlobal(DisplayConfigurationChanged{});
	}

	DisplayEnumeration Context::enumerateDisplays() {
		if (!is_main_thread())
			return {DisplayEnumerationStatus::WrongThread, {}};
		if (!events_)
			return {DisplayEnumerationStatus::NotInitialized, {}};
		bool	   snapshotRefreshed  = false;
		const bool useCurrentSnapshot = events_->dispatching;
		if (useCurrentSnapshot && !events_->displaySnapshotInitialized) {
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (!x11 && !wayland)
				return {DisplayEnumerationStatus::Unsupported, {}};
#endif
			return {DisplayEnumerationStatus::Failed, {}};
		}
		if (!supports(PlatformCapability::MonitorEnumeration) &&
			!useCurrentSnapshot) {
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			if (!x11 && !wayland)
				return {DisplayEnumerationStatus::Unsupported, {}};
			if (!refreshDisplaySnapshot())
				return {DisplayEnumerationStatus::Failed, {}};
			snapshotRefreshed = true;
			if (!supports(PlatformCapability::MonitorEnumeration))
				return {DisplayEnumerationStatus::Failed, {}};
#else
			return {DisplayEnumerationStatus::Unsupported, {}};
#endif
		}
		// Display lifecycle payloads are queued only after their registry
		// changes have been applied. Subscribers can read that synchronized
		// snapshot without trying to collect native events recursively.
		if (!useCurrentSnapshot && !snapshotRefreshed &&
			!refreshDisplaySnapshot())
			return {DisplayEnumerationStatus::Failed, {}};
		DisplayEnumeration result{DisplayEnumerationStatus::Succeeded, {}};
		try {
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
			const auto backend =
				events_->displayAuthority.value_or(WindowBackend::Automatic);
			result.displays.reserve(events_->displayBackends.size());
			if (events_->displayAuthority) {
				for (const auto &[id, source]: events_->displayBackends)
					if (source == backend && events_->displays.contains(id))
						result.displays.push_back(id);
			}
#else
			result.displays.reserve(events_->displays.size());
			for (const auto &[id, display]: events_->displays)
				result.displays.push_back(id);
#endif
		} catch (...) {
			return {DisplayEnumerationStatus::Failed, {}};
		}
		return result;
	}

	const Window *Context::findSurfaceWindow(SurfaceId id) const noexcept {
		if (!is_main_thread() || !events_ || !id)
			return nullptr;
		for (const auto &[windowId, window]: events_->windows)
			if (window->surface_->presentation == id)
				return window;
		return nullptr;
	}

	bool Context::hasSurface(SurfaceId id) const noexcept {
		return findSurfaceWindow(id) != nullptr;
	}

	bool Context::isGlobalSource(const detail::Surface &source) const noexcept {
		for (const auto &[id, window]: events_->windows) {
			auto &candidate = *window->surface_;
			if (candidate.backend == source.backend &&
				candidate.sink == source.sink)
				return &candidate == &source;
		}
		return false;
	}

	bool EventFilter::matches(const Event &event) const noexcept {
		return (!scope || *scope == platform::scope(event)) &&
			   (!type || *type == platform::type(event)) &&
			   (!window || *window == event.metadata.window) &&
			   (!device || *device == event.metadata.device);
	}

	EventSubscription &
	EventSubscription::operator=(EventSubscription &&other) noexcept {
		if (this != &other) {
			reset();
			listener_ = std::move(other.listener_);
		}
		return *this;
	}

	void EventSubscription::reset() noexcept {
		if (auto listener = listener_.lock())
			listener->active = false;
		listener_.reset();
	}

	EventLoopResult Context::pollEvents() {
		if (!is_main_thread())
			return EventLoopResult::WrongThread;
		if (!events_)
			return EventLoopResult::NotInitialized;
		auto &runtime = *events_;
		if (runtime.collecting)
			return EventLoopResult::Failed;
		ActiveOperation collection(runtime.collecting);

#if defined(LADYBYTE_MACOS) || defined(LADYBYTE_WINDOWS)
		if (detail::pollDesktop())
			publishGlobal(ApplicationQuitRequested{});
#endif
		bool healthy = true;
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
		const bool x11Healthy	  = !x11 || x11->poll();
		const bool waylandHealthy = !wayland || wayland->poll();
		if (!refreshDisplayAuthority())
			healthy = false;
		const auto ownsWindow = [&](const detail::LinuxConnection *connection) {
			return std::ranges::any_of(
				runtime.windows, [connection](const auto &entry) {
					return entry.second->surface_->connection() == connection;
				});
		};
		if (!x11Healthy && x11 && ownsWindow(x11.get()))
			healthy = false;
		if (!waylandHealthy && wayland && ownsWindow(wayland.get()))
			healthy = false;
#endif

		// A redraw listener can close or open windows. Keep only the registry
		// key across calls into user code.
		const auto end = runtime.lastRegistration;
		WindowId   cursor{};
		for (;;) {
			auto entry = runtime.windows.upper_bound(cursor);
			if (entry == runtime.windows.end() || entry->first > end)
				break;
			cursor		 = entry->first;
			auto &window = *entry->second;
			if (!window.surface_->maintain()) {
				window.close();
				continue;
			}
			if (window.surface_->takeRedraw())
				window.surface_->notifyRedraw();
		}

		const auto drops = runtime.queue.stats().rejected;
		if (drops != std::exchange(runtime.reportedDrops, drops))
			return EventLoopResult::Overflow;
		return healthy ? EventLoopResult::Succeeded : EventLoopResult::Failed;
	}

	EventLoopCapabilities Context::eventLoopCapabilities() const noexcept {
		if (!events_)
			return {};
#ifdef LADYBYTE_HOSTED
		return {EventLoopMode::NativeManaged, false, false, false};
#else
#ifdef LADYBYTE_MACOS
		if (detail::desktopLoopManaged())
			return {EventLoopMode::NativeManaged, false, false,
					bool(events_->waiter)};
#endif
#ifdef LADYBYTE_HEADLESS_ONLY
		const bool canWait = true;
#else
		const bool canWait = bool(events_->waiter);
#endif
		return {EventLoopMode::Manual, canWait, canWait, canWait};
#endif
	}

	EventLoopResult Context::waitEvents() {
		return waitForEvents(Nanoseconds::max());
	}

	EventLoopResult Context::waitEventsTimeout(core::f64 seconds) {
		if (!std::isfinite(seconds) || seconds < 0)
			return EventLoopResult::Failed;
		const auto nanos   = std::ceil(static_cast<long double>(seconds) *
									   Nanoseconds::period::den);
		const auto maximum = Nanoseconds::max() - Nanoseconds{1};
		const auto timeout =
			nanos >= static_cast<long double>(maximum.count())
				? maximum
				: Nanoseconds{static_cast<Nanoseconds::rep>(nanos)};
		return waitForEvents(timeout);
	}

	EventLoopResult Context::waitForEvents(Nanoseconds timeout) {
		if (!is_main_thread())
			return EventLoopResult::WrongThread;
		if (!events_)
			return EventLoopResult::NotInitialized;
		if (timeout == Nanoseconds{})
			return pollEvents();
		if (!eventLoopCapabilities().blockingWait)
			return EventLoopResult::Unsupported;
		if (events_->dispatching || events_->collecting)
			return EventLoopResult::Failed;
		const auto initial = pollEvents();
		if (initial != EventLoopResult::Succeeded || hasPendingEvents())
			return initial;

		EventLoopResult waited;
		if (events_->waiter) {
			std::array<detail::LinuxConnection *, 2> connections{};
			core::Size								 count{};
			if (x11 && x11->connectionHealthy())
				connections[count++] = x11.get();
			if (wayland && wayland->connectionHealthy())
				connections[count++] = wayland.get();
			ActiveOperation collection(events_->collecting);
			waited = events_->waiter->wait(timeout,
										   std::span(connections).first(count));
		} else {
			waited = events_->queue.wait(timeout) ? EventLoopResult::Succeeded
												  : EventLoopResult::TimedOut;
		}
		if (waited == EventLoopResult::Failed) {
			// Reconcile source loss discovered during prepare/finish before
			// returning the wait failure to the application.
			(void) pollEvents();
			return waited;
		}
		const auto collected = pollEvents();
		if (collected != EventLoopResult::Succeeded || hasPendingEvents())
			return collected;
		return waited;
	}

	EventLoopResult Context::wakeEventLoop() noexcept {
		if (!events_)
			return EventLoopResult::NotInitialized;
#ifdef LADYBYTE_HOSTED
		return EventLoopResult::Unsupported;
#else
		if (events_->waiter)
			events_->waiter->wake();
#ifndef LADYBYTE_HEADLESS_ONLY
		else
			return EventLoopResult::Unsupported;
#else
		else
			events_->queue.wake();
#endif
		return EventLoopResult::Succeeded;
#endif
	}

	EventQueueStatistics Context::eventQueueStatistics() const noexcept {
		if (!events_)
			return {};
		const auto stats = events_->queue.stats();
		return {stats.published, stats.consumed, stats.merged,
				stats.rejected,	 stats.pending,	 stats.peak};
	}

	core::Size Context::pendingEventCount() const noexcept {
		return events_ ? events_->queue.size() : 0;
	}

	void WindowState::apply(const Event &event) noexcept {
		auto &s = *this;
		if (const auto *created = event.get<WindowCreated>()) {
			s.width	 = created->width;
			s.height = created->height;
		}
		if (auto p = event.get<WindowMoved>()) {
			s.x = p->x;
			s.y = p->y;
		}
		if (auto p = event.get<WindowResized>()) {
			s.width	 = p->width;
			s.height = p->height;
		}
		const auto resizeFramebuffer = [&](int width, int height) {
			s.pixelWidth  = width;
			s.pixelHeight = height;
			s.scaleX =
				s.width > 0 && width > 0 ? core::f64(width) / s.width : s.scale;
			s.scaleY = s.height > 0 && height > 0 ? core::f64(height) / s.height
												  : s.scale;
		};
		if (auto p = event.get<WindowScaleChanged>())
			s.scaleX = s.scaleY = s.scale = p->scale;
		if (auto p = event.get<FramebufferResized>();
			p && (!event.metadata.surface ||
				  event.metadata.surface == s.surfaceIdentity))
			resizeFramebuffer(p->width, p->height);
		if (auto p = event.get<SurfaceResized>();
			p && p->surface && p->surface == s.surfaceIdentity)
			resizeFramebuffer(p->width, p->height);
		if (event.is<WindowFocused>())
			s.active = s.focused = true;
		if (event.is<WindowUnfocused>())
			s.active = s.focused = false;
		if (event.is<MouseEntered>())
			s.hovered = true;
		if (event.is<MouseLeft>())
			s.hovered = false;
		if (event.is<WindowCloseRequested>())
			s.closeRequested = true;
		if (const auto *created = event.get<SurfaceCreated>();
			created && created->surface > lastSurface_) {
			lastSurface_ = s.surfaceIdentity = created->surface;
			s.surface						 = true;
			++s.surfaceGeneration;
		}
		if (const auto *destroyed = event.get<SurfaceDestroyed>();
			destroyed && destroyed->surface &&
			(destroyed->surface > lastSurface_ ||
			 destroyed->surface == s.surfaceIdentity)) {
			lastSurface_	  = destroyed->surface;
			s.surface		  = false;
			s.surfaceIdentity = {};
			s.hovered		  = false;
		}
		if (auto p = event.get<WindowPropertiesChanged>()) {
			s.visible	  = p->visible.value_or(s.visible);
			s.fullscreen  = p->fullscreen.value_or(s.fullscreen);
			s.resizable	  = p->resizable.value_or(s.resizable);
			s.decorated	  = p->decorated.value_or(s.decorated);
			s.occluded	  = p->occluded.value_or(s.occluded);
			s.alwaysOnTop = p->alwaysOnTop.value_or(s.alwaysOnTop);
			s.active	  = p->active.value_or(s.active);
			s.modal		  = p->modal.value_or(s.modal);
			s.transparent = p->transparent.value_or(s.transparent);
			s.displayId	  = p->displayId.value_or(s.displayId);
			s.safeArea	  = p->safeArea.value_or(s.safeArea);
		}
		if (event.get<WindowMinimized>() || event.get<WindowMaximized>() ||
			event.get<WindowRestored>()) {
			s.minimized = event.get<WindowMinimized>();
			s.maximized = event.get<WindowMaximized>();
		}
	}

	void Context::applyEvent(const Event &event) {
		const auto found = events_->windows.find(event.metadata.window);
		if (found != events_->windows.end() &&
			found->second->surface_->sink == &events_->queue)
			found->second->state_.apply(event);
	}

	bool Context::nextEvent(Event &event) {
		if (!is_main_thread() || !events_ || events_->collecting ||
			events_->mode != EventDispatchMode::Manual)
			return false;
		auto next = events_->queue.pop();
		if (!next)
			return false;
		applyEvent(*next);
		event = std::move(*next);
		return true;
	}

	bool Context::peekEvent(Event &event) {
		if (!is_main_thread() || !events_)
			return false;
		auto next = events_->queue.peek();
		if (!next)
			return false;
		event = std::move(*next);
		return true;
	}

	EventSubscription Context::subscribeEvents(const EventFilter &filter,
											   EventCallback	  callback,
											   void				 *userData) {
		EventSubscription token;
		if (!is_main_thread() || !events_ || !callback)
			return token;
		try {
			if (!events_->dispatching)
				std::erase_if(events_->listeners, [](const auto &listener) {
					return !listener->active;
				});
			auto listener = std::make_shared<detail::EventListener>(
				detail::EventListener{filter, callback, userData});
			events_->listeners.push_back(listener);
			token.listener_ = listener;
		} catch (const std::bad_alloc &) {
		}
		return token;
	}

	EventLoopResult Context::setEventDispatchMode(EventDispatchMode mode) {
		if (!is_main_thread())
			return EventLoopResult::WrongThread;
		if (!events_)
			return EventLoopResult::NotInitialized;
		if (events_->dispatching || (mode != EventDispatchMode::Manual &&
									 mode != EventDispatchMode::Callback))
			return EventLoopResult::Failed;
		events_->mode = mode;
		return EventLoopResult::Succeeded;
	}

	EventDispatchMode Context::eventDispatchMode() const noexcept {
		return events_ ? events_->mode : EventDispatchMode::Manual;
	}

	core::Size Context::dispatchEvents() {
		if (!is_main_thread() || !events_ || events_->dispatching ||
			events_->collecting || events_->mode != EventDispatchMode::Callback)
			return 0;
		auto		   &runtime = *events_;
		ActiveOperation dispatch(runtime.dispatching);
		const auto		count	  = runtime.queue.size();
		const auto		listeners = runtime.listeners.size();
		for (core::Size i = 0; i < count; ++i) {
			const auto event = runtime.queue.pop();
			applyEvent(*event);
			for (core::Size j = 0; j < listeners; ++j) {
				auto listener = runtime.listeners[j];
				if (!listener->active || !listener->filter.matches(*event))
					continue;
				try {
					listener->callback(*event, listener->userData);
				} catch (...) {
					using namespace core::io::logging;
					getLogger("Ladybyte")
						.log(LogLevel::Error,
							 "Platform event subscriber threw");
				}
			}
		}
		std::erase_if(runtime.listeners,
					  [](const auto &listener) { return !listener->active; });
		return count;
	}

	Window *Context::findWindow(WindowId id) noexcept {
		return const_cast<Window *>(std::as_const(*this).findWindow(id));
	}

	const Window *Context::findWindow(WindowId id) const noexcept {
		if (!is_main_thread() || !events_ || !id)
			return nullptr;
		const auto entry = events_->windows.find(id);
		return entry == events_->windows.end() ? nullptr : entry->second;
	}

	bool Context::hasWindow(WindowId id) const noexcept {
		return findWindow(id) != nullptr;
	}

	WindowId Window::id() const noexcept {
		return registration_;
	}
} // namespace ladybyte::platform
