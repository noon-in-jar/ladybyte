#include <atomic>
#include <exception>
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
		// Other backends use host-owned services or per-window connections.
		bool initializeBackend() noexcept { return true; }
#endif
#ifdef LADYBYTE_WINDOWS
		void shutdownBackend() noexcept;
#endif
	}

	Context::Context() noexcept {
		if (!is_main_thread() || active.test_and_set(std::memory_order_acquire))
			return;
		initialized = detail::initializeBackend();
		if (!initialized)
			active.clear(std::memory_order_release);
	}

	Context::~Context() noexcept {
		if (!initialized)
			return;
		if (!is_main_thread() || resources)
			std::terminate();
#ifdef LADYBYTE_WINDOWS
		detail::shutdownBackend();
#endif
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
