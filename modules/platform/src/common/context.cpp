#include <detail/linux/connection.h>
#include <ladybyte/core/assert.h>
#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/platform/context.h>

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
	}

	namespace detail {
#if defined(LADYBYTE_MACOS) || defined(LADYBYTE_WINDOWS)
		bool initializeBackend() noexcept;
#else
		// Linux display connections are opened on demand. Hosted services
		// are supplied by the host.
		bool initializeBackend() noexcept { return true; }
#endif
#ifdef LADYBYTE_WINDOWS
		void shutdownBackend() noexcept;
#endif
	}

	detail::ContextBorrower::ContextBorrower(Context &context) noexcept :
		context(context) {
		context.borrowers.fetch_add(1, std::memory_order_relaxed);
	}

	detail::ContextBorrower::~ContextBorrower() noexcept {
		context.borrowers.fetch_sub(1, std::memory_order_acq_rel);
	}

	Context::Context() noexcept {
		using namespace core::io::logging;
		if (!is_main_thread()) {
			getLogger("Ladybyte").log(LogLevel::Error,
				"Platform context initialization requires the main thread");
			return;
		}
		if (active.test_and_set(std::memory_order_acquire)) {
			getLogger("Ladybyte").log(LogLevel::Error,
				"Platform context initialization failed: another context is active");
			return;
		}
		initialized = detail::initializeBackend();
		if (!initialized) {
			active.clear(std::memory_order_release);
			getLogger("Ladybyte").log(LogLevel::Error,
				"Platform context initialization failed: native backend startup failed");
		}
	}

	Context::~Context() noexcept {
		if (borrowers.load(std::memory_order_acquire) != 0)
			core::diagnostics::panic("Platform context destroyed with live borrowers");
		if (!initialized)
			return;
		if (!is_main_thread())
			core::diagnostics::panic("Platform context destroyed off its main thread");
		if (resources)
			core::diagnostics::panic("Platform context destroyed with live native resources");
#ifdef LADYBYTE_WINDOWS
		detail::shutdownBackend();
#endif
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
}
