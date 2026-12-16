#pragma once

#include <ladybyte/core/export.h>

#include <filesystem>
#include <optional>

namespace ladybyte::core::io::filesystem {
	/// Capacity, free and caller-available bytes on the filesystem containing
	/// path. Returns nullopt on failure or when host storage is hidden.
	[[nodiscard]] LADYBYTE_CORE_API std::optional<std::filesystem::space_info>
	storageInfo(const std::filesystem::path& path = ".");
}  // namespace ladybyte::core::io::filesystem
