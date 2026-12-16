#pragma once

#include <ladybyte/core/export.h>
#include <ladybyte/core/types.h>
#include <ladybyte/core/version.h>

#include <optional>
#include <string>

namespace ladybyte::core::system {

	using core::BuildInfo;
	using core::buildInfo;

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
		std::optional<u64> totalBytes;
		/// @brief Estimated available RAM in bytes, if reported by the host.
		std::optional<u64> availableBytes;
	};

	/// @brief Query host processor information, leaving unavailable fields
	/// empty.
	[[nodiscard]] LADYBYTE_CORE_API CpuInfo cpuInfo();
	/// @brief Query host memory information.
	/// @return A snapshot with empty fields for unavailable measurements.
	[[nodiscard]] LADYBYTE_CORE_API MemoryInfo memoryInfo();
}  // namespace ladybyte::core::system
