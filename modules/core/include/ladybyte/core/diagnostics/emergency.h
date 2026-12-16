#pragma once

#include <ladybyte/core/export.h>

#include <string_view>

namespace ladybyte::core::diagnostics {
	/// Best-effort raw stderr output. No allocation, formatting or logging.
	LADYBYTE_CORE_API void emergencyWrite(std::string_view message) noexcept;
}  // namespace ladybyte::core::diagnostics
