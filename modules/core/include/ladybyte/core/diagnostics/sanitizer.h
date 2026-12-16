/// @file
/// @brief Sanitizer instrumentation reported by the linked Core library.
#pragma once

#include <ladybyte/core/export.h>

namespace ladybyte::core::diagnostics {
	struct SanitizerInfo {
		bool address{};
		bool thread{};
		bool undefinedBehavior{};
		bool memory{};
		bool leak{};
	};

	/// @brief Report enabled instrumentation, including hardware address
	/// checking.
	[[nodiscard]] LADYBYTE_CORE_API SanitizerInfo sanitizerInfo() noexcept;
}  // namespace ladybyte::core::diagnostics
