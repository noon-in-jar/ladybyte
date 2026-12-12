#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ladybyte::core {

	/// Target and toolchain used to compile the linked Core library.
	struct BuildInfo {
		std::string_view platform;
		std::string_view architecture;
		std::string_view compiler;
		std::string_view compilerVersion;
		unsigned pointerBits;
	};

	/// Missing values mean the host did not expose this information.
	struct CpuInfo {
		std::optional<std::string> name;
		std::optional<unsigned> physicalCores;
		std::optional<unsigned> logicalCores;
	};

	/// System RAM in bytes. Available memory is a platform-specific estimate.
	struct MemoryInfo {
		std::optional<std::uint64_t> totalBytes;
		std::optional<std::uint64_t> availableBytes;
	};

	[[nodiscard]] BuildInfo buildInfo() noexcept;
	[[nodiscard]] CpuInfo cpuInfo();
	[[nodiscard]] MemoryInfo memoryInfo();

	/// Capacity, free and caller-available bytes on the filesystem containing
	/// path. Returns nullopt on failure or when host storage is hidden.
	[[nodiscard]] std::optional<std::filesystem::space_info>
	storageInfo(const std::filesystem::path &path = ".");

} // namespace ladybyte::core
