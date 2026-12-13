/// @file
/// @brief Internal memory diagnostics for instrumented builds.
#pragma once
#include <ladybyte/core/types.h>
#include <cstddef>
#ifndef __has_feature
#define __has_feature(x) 0
#endif
#if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__)
#include <sanitizer/asan_interface.h>
#endif
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#endif
#ifdef LADYBYTE_VALGRIND
#include <valgrind/memcheck.h>
#endif

namespace ladybyte::core::memory {
	/// @brief Mark the next n bytes at p inaccessible to supported diagnostics.
	inline void invalidate(void *p, Size n) {
#if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__)
		__asan_poison_memory_region(p, n);
#endif
#if __has_feature(memory_sanitizer)
		__msan_poison(p, n);
#endif
#ifdef LADYBYTE_VALGRIND
		VALGRIND_MAKE_MEM_NOACCESS(p, n);
#endif
		(void) p;
		(void) n;
	}

	/// @brief Restore addressability without promising initialized contents.
	inline void expose(void *p, Size n) {
#if __has_feature(address_sanitizer) || defined(__SANITIZE_ADDRESS__)
		__asan_unpoison_memory_region(p, n);
#endif
#ifdef LADYBYTE_VALGRIND
		VALGRIND_MAKE_MEM_UNDEFINED(p, n);
#endif
		(void) p;
		(void) n;
	}

	/// @brief Mark the next n bytes at p accessible and initialized.
	inline void known(void *p, Size n) {
		expose(p, n);
#if __has_feature(memory_sanitizer)
		__msan_unpoison(p, n);
#endif
#ifdef LADYBYTE_VALGRIND
		VALGRIND_MAKE_MEM_DEFINED(p, n);
#endif
	}

	/// @brief Expose a new allocation and mark its contents uninitialized.
	inline void fresh(void *p, Size n) {
		expose(p, n);
#if __has_feature(memory_sanitizer)
		__msan_allocated_memory(p, n);
#endif
	}
} // namespace ladybyte::core::memory
