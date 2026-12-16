#pragma once

#include <ladybyte/core/export.h>
#include <ladybyte/core/io/logging/log_level.h>

#include <string>

namespace ladybyte::core::io::logging {
	/// Output and filtering settings copied when a logger is created.
	struct LADYBYTE_CORE_API LogConfig {
		/// @return Info if Core was built with NDEBUG, otherwise Trace.
		static LogLevel defaultLevel() noexcept;
		/// Lowest severity to emit. Use LogLevel::Off to silence the logger.
		LogLevel level = defaultLevel();
		/// Enable console output or Logcat on Android.
		bool console = true;
		/// Append to this path when nonempty. Web rejects file output.
		std::string file;
		/// Include the calling file name and line number in each entry.
		bool showSource = false;
	};
}  // namespace ladybyte::core::io::logging
