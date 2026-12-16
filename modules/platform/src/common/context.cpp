#include <ladybyte/core/assert.h>
#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/platform/context.h>

#include <cstdlib>

#include <detail/event_runtime.h>
#include <detail/linux/connection.h>

#if defined(__APPLE__)
#include <pthread.h>
#elif defined(LADYBYTE_ANDROID)
#include <unistd.h>
#elif defined(LADYBYTE_WEB)
#include <emscripten/threading.h>
#endif

namespace ladybyte::platform {
	namespace {
		// Reserve the process slot through startup and shutdown. Backend
		// resources and thread ownership live in the context itself.
		constinit std::atomic_flag active;
	}  // namespace

	namespace detail {
#if defined(LADYBYTE_MACOS) || defined(LADYBYTE_WINDOWS)
		bool initializeBackend() noexcept;
#else
		// Linux display connections are optional. Hosted services
		// are supplied by the host.
		bool initializeBackend() noexcept {
			return true;
		}
#endif
#ifdef LADYBYTE_WINDOWS
		void shutdownBackend() noexcept;
#endif
	}  // namespace detail

	detail::ContextBorrower::ContextBorrower(Context& context) noexcept
	    : context(context) {
		context.borrowers.fetch_add(1, std::memory_order_relaxed);
	}

	detail::ContextBorrower::~ContextBorrower() noexcept {
		context.borrowers.fetch_sub(1, std::memory_order_acq_rel);
	}

	Context::Context() noexcept {
		using namespace core::io::logging;
		if (!is_main_thread()) {
			getLogger("Ladybyte")
			    .log(LogLevel::Error, "Platform context initialization requires the main thread");
			return;
		}
		if (active.test_and_set(std::memory_order_acquire)) {
			getLogger("Ladybyte")
			    .log(LogLevel::Error,
				     "Platform context initialization failed: another context is active");
			return;
		}
		initialized = detail::initializeBackend();
		if (!initialized) {
			active.clear(std::memory_order_release);
			getLogger("Ladybyte")
			    .log(LogLevel::Error,
				     "Platform context initialization failed: native backend startup failed");
			return;
		}
		try {
			events_ = std::make_unique<EventRuntime>();
			events_->waiter = detail::createWaiter();
			events_->queue.setWakeTarget(events_->waiter);
#ifdef LADYBYTE_MACOS
			events_->nativeEvents = detail::installDesktopEvents(
			    events_->queue,
			    [this] {
				    notifyDisplayConfigurationChanged();
			    },
			    events_->monitorHotplugObserver);
#endif
#ifdef LADYBYTE_WINDOWS
			events_->nativeEvents = detail::installDisplayNotifications(
			    [this] {
				    notifyDisplayConfigurationChanged();
			    },
			    events_->monitorHotplugObserver);
#endif
#ifdef LADYBYTE_IOS
			events_->nativeEvents = detail::installHostedDisplayNotifications(
			    [this] {
				    notifyDisplayConfigurationChanged();
			    },
			    events_->monitorHotplugObserver);
#endif
		} catch (const std::bad_alloc&) {
			events_.reset();
#ifdef LADYBYTE_WINDOWS
			detail::shutdownBackend();
#endif
			initialized = false;
			active.clear(std::memory_order_release);
			return;
		}
		// Install observers before the initial snapshot so notifications queued
		// during startup are reconciled against the same identity registry.
#if defined(LADYBYTE_MACOS) || defined(LADYBYTE_WINDOWS) || defined(LADYBYTE_IOS)
		(void)refreshDisplaySnapshot();
#endif
#ifdef LADYBYTE_HEADLESS_ONLY
		events_->displaySnapshotInitialized = true;
#endif
		// A missing display must still permit use of the in-memory backend.
#ifdef LADYBYTE_WAYLAND
		if (std::getenv("WAYLAND_SOCKET") || std::getenv("WAYLAND_DISPLAY") ||
		    std::getenv("XDG_RUNTIME_DIR")) {
			connect_wayland();
		}
#endif
#ifdef LADYBYTE_X11
		if (const auto* display = std::getenv("DISPLAY"); display && *display) {
			connect_x11();
		}
#endif
		(void)refreshDisplayAuthority();
		refresh_capabilities();
	}

#ifdef LADYBYTE_WAYLAND
	void Context::connect_wayland() noexcept {
		if (wayland) {
			return;
		}
		try {
			wayland = detail::connectWayland();
			if (wayland) {
				wayland->observe(*this);
			}
		} catch (const std::bad_alloc&) {
			return;
		}
		if (wayland) {
			refresh_capabilities();
		}
	}
#endif

#ifdef LADYBYTE_X11
	void Context::connect_x11() noexcept {
		if (x11) {
			return;
		}
		try {
			x11 = detail::connectX11();
			if (x11) {
				x11->observe(*this);
			}
		} catch (const std::bad_alloc&) {
			return;
		}
		if (x11) {
			refresh_capabilities();
		}
	}
#endif

	Context::~Context() noexcept {
		if (borrowers.load(std::memory_order_acquire) != 0) {
			core::diagnostics::panic("Platform context destroyed with live borrowers");
		}
		if (!initialized) {
			return;
		}
		if (!is_main_thread()) {
			core::diagnostics::panic("Platform context destroyed off its main thread");
		}
		if (resources) {
			core::diagnostics::panic("Platform context destroyed with live native resources");
		}
		events_->nativeEvents.reset();
#ifdef LADYBYTE_WINDOWS
		detail::shutdownBackend();
#endif
		events_->queue.setWakeTarget({});
		events_->queue.shutdown();
		events_.reset();
		wayland.reset();
		x11.reset();
		active.clear(std::memory_order_release);
	}

	bool Context::is_main_thread() const noexcept {
#if defined(__APPLE__)
		return pthread_main_np() != 0;
#elif defined(LADYBYTE_ANDROID)
		return gettid() == getpid();
#elif defined(LADYBYTE_WEB)
		return emscripten_is_main_runtime_thread() != 0;
#else
		return owner == std::this_thread::get_id();
#endif
	}
}  // namespace ladybyte::platform
