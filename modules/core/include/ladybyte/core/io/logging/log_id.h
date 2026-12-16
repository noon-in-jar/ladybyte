#pragma once

#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/core/types.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <source_location>
#include <string_view>
#include <system_error>

namespace ladybyte::core::io::logging {
	/// Log a prefix and numeric ID to Ladybyte using a stack buffer.
	/// On iOS before 16.3, even integer std::format instantiates unavailable
	/// floating-point conversions in libc++.
	template <Size N>
	void logId(LogLevel level,
	           const char (&prefix)[N],
	           u64 id,
	           std::source_location where = std::source_location::current()) noexcept {
		auto logger = getLogger("Ladybyte");
		if (!logger.enabled(level)) {
			return;
		}
		char buffer[N + std::numeric_limits<u64>::digits10];
		std::memcpy(buffer, prefix, N - 1);
		auto result = std::to_chars(buffer + N - 1, buffer + sizeof(buffer), id);
		if (result.ec == std::errc{}) {
			logger.log(level, std::string_view(buffer, result.ptr - buffer), where);
		}
	}
}  // namespace ladybyte::core::io::logging
