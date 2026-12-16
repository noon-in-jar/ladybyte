#pragma once

#include <stdexcept>

#if defined(__EMSCRIPTEN_PTHREADS__)
#include <emscripten/threading.h>
#endif

namespace ladybyte::core::concurrency::detail {
	inline bool blockingAllowed() noexcept {
#if defined(__EMSCRIPTEN_PTHREADS__)
		return !emscripten_is_main_browser_thread();
#elif defined(__EMSCRIPTEN__)
		return false;
#else
		return true;
#endif
	}

	inline void requireBlockingAllowed() {
		if (!blockingAllowed()) {
			throw std::logic_error("Blocking is unavailable on this thread");
		}
	}
}  // namespace ladybyte::core::concurrency::detail
