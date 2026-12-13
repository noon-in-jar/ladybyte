#pragma once

#include <ladybyte/core/io/logging.h>

// Transitional names for existing Core callers.
namespace ladybyte::core {
	using io::logging::Logger;
	using io::logging::LogConfig;
	using io::logging::LogLevel;
	using io::logging::initializeLogging;
	using io::logging::shutdownLogging;
	using io::logging::createLogger;
	using io::logging::getLogger;
} // namespace ladybyte::core
