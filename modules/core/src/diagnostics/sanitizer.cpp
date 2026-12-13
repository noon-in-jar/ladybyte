#include <ladybyte/core/diagnostics/sanitizer.h>

#ifndef __has_feature
#define __has_feature(feature) 0
#endif

namespace ladybyte::core::diagnostics {
	SanitizerInfo sanitizerInfo() noexcept {
		SanitizerInfo info{};
#if defined(LADYBYTE_SANITIZER_ADDRESS) ||                                     \
	defined(LADYBYTE_SANITIZER_HWADDRESS) || defined(__SANITIZE_ADDRESS__) ||  \
	defined(__SANITIZE_HWADDRESS__) || __has_feature(address_sanitizer) ||     \
	__has_feature(hwaddress_sanitizer)
		info.address = true;
#endif
#if defined(LADYBYTE_SANITIZER_THREAD) || defined(__SANITIZE_THREAD__) ||      \
	__has_feature(thread_sanitizer)
		info.thread = true;
#endif
#if defined(LADYBYTE_SANITIZER_UNDEFINED) ||                                   \
	__has_feature(undefined_behavior_sanitizer)
		info.undefinedBehavior = true;
#endif
#if defined(LADYBYTE_SANITIZER_MEMORY) || __has_feature(memory_sanitizer)
		info.memory = true;
#endif
#if defined(LADYBYTE_SANITIZER_LEAK) || __has_feature(leak_sanitizer)
		info.leak = true;
#endif
		return info;
	}
} // namespace ladybyte::core::diagnostics
