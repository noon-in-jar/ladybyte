/// @file ladybyte/core/logging.h
/// @brief Synchronous logging for framework and application diagnostics.
#pragma once

#include <format>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ladybyte::core {

	/// Message severities in ascending order, followed by the disabled
	/// threshold.
	enum class LogLevel {
		Trace,	  ///< Detailed execution steps.
		Debug,	  ///< Diagnostic information for developers.
		Info,	  ///< Normal application events.
		Warning,  ///< Unexpected conditions that allow continued operation.
		Error,	  ///< Failed operations. Flushes automatically.
		Critical, ///< Severe failures. Flushes without terminating the process.
		Off		  ///< Suppresses all messages and is never emitted.
	};

	/// Output and filtering settings copied when a logger is created.
	struct LogConfig {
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

	/// A copyable handle that expires when its logging session ends.
	/// Handles may be shared across threads. Empty or expired handles ignore
	/// writes. Formatted calls accept standard C++ format literals and capture
	/// the call site. Disabled levels skip formatting, but arguments are still
	/// evaluated. Formatting and output failures may drop messages.
	class Logger {
		struct Impl;
		std::weak_ptr<Impl> impl;
		explicit Logger(const std::shared_ptr<Impl> &value) : impl(value) {
		}
		// Capture the caller before entering a convenience method.
		template<class... Args>
		struct Message {
			std::format_string<Args...> format;
			std::source_location		where;

			template<class T>
			consteval Message(
				const T				&text,
				std::source_location source = std::source_location::current()) :
				format(text), where(source) {
			}
		};

		template<class... Args>
		using Format = Message<std::type_identity_t<Args>...>;
		friend struct LoggingSession;

		void write(LogLevel, std::string_view,
				   std::source_location) const noexcept;

	  public:
		/// Construct an empty handle.
		Logger() = default;
		/// @return True while the handle refers to an active logger, even if
		/// silenced.
		explicit operator bool() const noexcept;
		/// @return True if the active logger accepts @p level. Off always
		/// returns false.
		bool enabled(LogLevel level) const noexcept;
		/// Set the minimum severity for all handles to this logger.
		void setLevel(LogLevel level) const noexcept;
		/// Flush buffered output for this logger. Empty handles do nothing.
		void flush() const noexcept;
		/// @brief Write runtime text verbatim if the severity is enabled.
		/// @param level Severity of the entry.
		/// @param message Text to write, including any literal braces.
		/// @param where Source location to report when enabled. Defaults to the
		/// caller.
		void log(LogLevel level, std::string_view message,
				 std::source_location where =
					 std::source_location::current()) const noexcept {
			write(level, message, where);
		}

		/// @brief Format and write a message at the requested severity if
		/// enabled.
		/// @param level Severity of the entry.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void log(LogLevel level, Format<Args...> message,
				 Args &&...args) const noexcept
			requires(sizeof...(Args) > 0)
		{
			formatted(level, message, std::forward<Args>(args)...);
		}

		/// @brief Trace an execution step.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void trace(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Trace, message, std::forward<Args>(args)...);
		}

		/// @brief Write a debugging diagnostic.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void debug(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Debug, message, std::forward<Args>(args)...);
		}

		/// @brief Report a normal event.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void info(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Info, message, std::forward<Args>(args)...);
		}

		/// @brief Report a recoverable problem.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void warning(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Warning, message, std::forward<Args>(args)...);
		}

		/// @brief Report an error and flush the logger.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void error(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Error, message, std::forward<Args>(args)...);
		}

		/// @brief Report a critical failure and flush without terminating the
		/// process.
		/// @param message Compile-time checked format string.
		/// @param args Values to format.
		template<class... Args>
		void critical(Format<Args...> message, Args &&...args) const noexcept {
			formatted(LogLevel::Critical, message, std::forward<Args>(args)...);
		}

	  private:
		template<class... Args>
		void formatted(LogLevel level, Format<Args...> message,
					   Args &&...args) const noexcept {
			if (!enabled(level))
				return;
			try {
				write(level,
					  std::format(message.format, std::forward<Args>(args)...),
					  message.where);
			} catch (...) {
				// A failing formatter must not interrupt the caller.
			}
		}
	};

	/// @brief Start a logging session with Ladybyte and Application loggers.
	/// @param defaults Settings for both initial loggers and new loggers
	/// without overrides.
	/// @return True on success or if already initialized. Failure permits a
	/// retry. Repeated calls preserve the original defaults. Session changes
	/// and lookups are serialized.
	bool initializeLogging(const LogConfig &defaults = {}) noexcept;

	/// End the current session and invalidate its handles. Repeated calls are
	/// safe. In-flight writes may finish after return. Join writers first to
	/// ensure completion.
	void shutdownLogging() noexcept;

	/// @brief Look up a logger without creating it.
	/// @param name Registered name. Defaults to Application.
	/// @return An empty handle if the session or name is missing.
	Logger getLogger(std::string_view name = "Application") noexcept;

	/// @brief Create a logger using the session defaults or retrieve an
	/// existing one.
	/// @param name Nonempty logger name.
	/// @return An empty handle for an invalid name, inactive session or
	/// creation failure.
	Logger createLogger(std::string_view name) noexcept;

	/// @brief Create a logger with explicit settings or retrieve an existing
	/// one.
	/// @param name Nonempty logger name.
	/// @param config Complete settings for a new logger. Existing loggers keep
	/// their settings.
	/// @return An empty handle for an invalid name, inactive session or
	/// creation failure.
	Logger createLogger(std::string_view name,
						const LogConfig &config) noexcept;

} // namespace ladybyte::core
