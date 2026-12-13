/**
 * @file ladybyte/core.h
 * @brief Core library declarations.
 */
#pragma once

/// @brief Public APIs for the LadyByte libraries.
namespace ladybyte {

	/// @brief Shared library information and core utilities.
	namespace core {

		/// @brief Returns the version compiled into the Core library.
		/// @return A null-terminated string valid for the lifetime of the
		/// program.
		/// @details A clean release build returns the exact tag. Later builds
		/// append the branch name or detached commit hash. Modified builds end
		/// in `+dirty`.
		[[nodiscard]] const char *version() noexcept;

	} // namespace core
} // namespace ladybyte

#include <ladybyte/core/system.h>
#include <ladybyte/core/memory.h>
#include <ladybyte/core/logging.h>
#include <ladybyte/core/events.h>
