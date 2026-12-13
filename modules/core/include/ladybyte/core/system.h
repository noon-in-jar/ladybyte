/// @file
/// @brief Build metadata and host resource queries.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ladybyte::core {

	/// Target and toolchain used to compile the linked Core library.
	struct BuildInfo {
		/// @brief Target operating system or host environment.
		std::string_view platform;
		/// @brief Processor architecture of the linked binary.
		std::string_view architecture;
		/// @brief Compiler identifier recorded by CMake.
		std::string_view compiler;
		/// @brief Compiler version used to build Core.
		std::string_view compilerVersion;
		/// @brief Width of a pointer in bits.
		unsigned pointerBits;
	};

	/// Missing values mean the host did not expose this information.
	struct CpuInfo {
		/// @brief Processor model reported by the host.
		std::optional<std::string> name;
		/// @brief Physical processor core count, when available.
		std::optional<unsigned> physicalCores;
		/// @brief Logical processors available for concurrent execution.
		std::optional<unsigned> logicalCores;
	};

	/// System RAM in bytes. Available memory is a platform-specific estimate.
	struct MemoryInfo {
		/// @brief Total system RAM in bytes, if reported by the host.
		std::optional<std::uint64_t> totalBytes;
		/// @brief Estimated available RAM in bytes, if reported by the host.
		std::optional<std::uint64_t> availableBytes;
	};

	/// @brief Return build metadata with strings backed by static storage.
	[[nodiscard]] BuildInfo buildInfo() noexcept;
	/// @brief Query host processor information, leaving unavailable fields
	/// empty.
	[[nodiscard]] CpuInfo cpuInfo();
	/// @brief Query host memory information.
	/// @return A snapshot with empty fields for unavailable measurements.
	[[nodiscard]] MemoryInfo memoryInfo();

	/// Capacity, free and caller-available bytes on the filesystem containing
	/// path. Returns nullopt on failure or when host storage is hidden.
	[[nodiscard]] std::optional<std::filesystem::space_info>
	storageInfo(const std::filesystem::path &path = ".");

} // namespace ladybyte::core
