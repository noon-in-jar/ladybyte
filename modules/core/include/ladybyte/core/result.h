/// @file
/// @brief A value or a Core operation error.
#pragma once

#include <expected>

namespace ladybyte::core {
	enum class Error {
		InvalidJob,
		Closed,
		NoMemory,
		JobFailed,
		Unavailable,
		InvalidArgument,
	};

	template <typename T, typename E = Error>
	using Result = std::expected<T, E>;
}  // namespace ladybyte::core
