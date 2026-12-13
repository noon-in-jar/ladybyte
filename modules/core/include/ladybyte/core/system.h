#pragma once

#include <ladybyte/core/system/info.h>
#include <ladybyte/core/io/filesystem/storage.h>

// Transitional names for existing Core callers.
namespace ladybyte::core {
	using system::CpuInfo;
	using system::MemoryInfo;
	using system::cpuInfo;
	using system::memoryInfo;
} // namespace ladybyte::core

// Transitional names for existing Core callers.
namespace ladybyte::core {
	using io::filesystem::storageInfo;
} // namespace ladybyte::core
