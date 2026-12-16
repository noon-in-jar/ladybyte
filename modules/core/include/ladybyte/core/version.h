/// @file
/// @brief Version and build metadata for the linked Core library.
#pragma once

#include <ladybyte/core/export.h>
#include <ladybyte/core/types.h>

#include <compare>
#include <string_view>

namespace ladybyte::core {
	/// @brief Numeric version components, ordered from major to patch.
	struct Version {
		u32 major{};
		u32 minor{};
		u32 patch{};

		auto operator<=>(const Version&) const = default;
	};

	/// @brief Target, toolchain and build mode used to compile Core.
	struct BuildInfo {
		std::string_view platform;
		std::string_view architecture;
		std::string_view compiler;
		std::string_view compilerVersion;

		unsigned pointerBits{};
		bool debug{};
	};

	/// @brief Return the compiled version string, including any Git suffixes.
	/// @return A null-terminated string valid for the lifetime of the program.
	[[nodiscard]] LADYBYTE_CORE_API const char* version() noexcept;

	/// @brief Return the numeric version, ignoring prerelease and build suffixes.
	/// @return Zero for all components if the version cannot be represented.
	[[nodiscard]] LADYBYTE_CORE_API Version semanticVersion() noexcept;

	/// @brief Return build metadata with strings backed by static storage.
	[[nodiscard]] LADYBYTE_CORE_API BuildInfo buildInfo() noexcept;

	/// @brief Return true if Core was compiled without NDEBUG.
	[[nodiscard]] LADYBYTE_CORE_API bool isDebugBuild() noexcept;

	/// @brief Return true if Core was compiled with NDEBUG.
	[[nodiscard]] LADYBYTE_CORE_API bool isReleaseBuild() noexcept;
}  // namespace ladybyte::core
