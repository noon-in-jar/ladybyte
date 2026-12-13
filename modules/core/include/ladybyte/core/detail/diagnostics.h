/// @file
/// @brief Internal diagnostics for hosts without full std::format support.
#pragma once
#include <charconv>
#include <cstdint>
#include <cstring>
#include <ladybyte/core/logging.h>
#include <limits>

namespace ladybyte::core::detail {
	/// Append a numeric ID without allocating inside window teardown.
	/// On iOS before 16.3, even integer std::format instantiates unavailable
	/// floating-point conversions in libc++.
	template<std::size_t N>
	void logId(
		LogLevel level, const char (&prefix)[N], std::uint64_t id,
		std::source_location where = std::source_location::current()) noexcept {
		auto logger = getLogger("Ladybyte");
		if (!logger.enabled(level))
			return;
		char buffer[N + std::numeric_limits<std::uint64_t>::digits10];
		std::memcpy(buffer, prefix, N - 1);
		auto result =
			std::to_chars(buffer + N - 1, buffer + sizeof(buffer), id);
		if (result.ec == std::errc{})
			logger.log(level, std::string_view(buffer, result.ptr - buffer),
					   where);
	}
} // namespace ladybyte::core::detail
