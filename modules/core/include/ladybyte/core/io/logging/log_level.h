#pragma once

namespace ladybyte::core::io::logging {

	/// Message severities in ascending order, followed by the disabled
	/// threshold.
	enum class LogLevel {
		Trace,     ///< Detailed execution steps.
		Debug,     ///< Diagnostic information for developers.
		Info,      ///< Normal application events.
		Warning,   ///< Unexpected conditions that allow continued operation.
		Error,     ///< Failed operations. Flushes automatically.
		Critical,  ///< Severe failures. Flushes without terminating the process.
		Off        ///< Suppresses all messages and is never emitted.
	};
}  // namespace ladybyte::core::io::logging
