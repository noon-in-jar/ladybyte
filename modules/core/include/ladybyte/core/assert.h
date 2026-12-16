/// @file
/// @brief Fatal assertions and always-on verification.
#pragma once

#include <ladybyte/core/config.h>
#include <ladybyte/core/export.h>

#include <source_location>
#include <string_view>

namespace ladybyte::core::diagnostics {
	struct AssertionInfo {
		std::string_view expression;
		std::string_view message;
		std::source_location source;
	};

	using AssertionHandler = void (*)(const AssertionInfo&) noexcept;

	/// @brief Register a fatal reporter, or pass null to restore the default.
	/// @details Handlers may be invoked from any thread and receive borrowed
	/// data.
	LADYBYTE_CORE_API void setAssertionHandler(AssertionHandler handler) noexcept;
	[[nodiscard]] LADYBYTE_CORE_API AssertionHandler assertionHandler() noexcept;

	[[noreturn]] LADYBYTE_CORE_API void
	panic(std::string_view message,
	      std::source_location source = std::source_location::current()) noexcept;

	namespace detail {
		[[noreturn]] LADYBYTE_CORE_API void assertionFailed(const AssertionInfo& info) noexcept;
	}
}  // namespace ladybyte::core::diagnostics

#define LADYBYTE_VERIFY_MSG(condition, message)                                                    \
	do {                                                                                           \
		if (static_cast<bool>(condition))                                                          \
			break;                                                                                 \
		::ladybyte::core::diagnostics::detail::assertionFailed(                                    \
		    {#condition, (message), ::std::source_location::current()});                           \
	} while (false)

#define LADYBYTE_VERIFY(condition) LADYBYTE_VERIFY_MSG(condition, "")

#if LADYBYTE_ENABLE_ASSERTIONS
#define LADYBYTE_ASSERT_MSG(condition, message) LADYBYTE_VERIFY_MSG(condition, message)
#define LADYBYTE_ASSERT(condition)              LADYBYTE_VERIFY(condition)
#else
#define LADYBYTE_ASSERT_MSG(condition, message) ((void)0)
#define LADYBYTE_ASSERT(condition)              ((void)0)
#endif
