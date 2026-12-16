#pragma once

#include <ladybyte/core/io/filesystem/storage.h>
#include <ladybyte/core/system/info.h>

// Transitional names for existing Core callers.
namespace ladybyte::core {
	using system::CpuInfo;
	using system::cpuInfo;
	using system::MemoryInfo;
	using system::memoryInfo;
}  // namespace ladybyte::core

// Transitional names for existing Core callers.
namespace ladybyte::core {
	using io::filesystem::storageInfo;
}  // namespace ladybyte::core
