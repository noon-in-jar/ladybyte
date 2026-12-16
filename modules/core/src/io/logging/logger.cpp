#include <ladybyte/core/io/logging/logger.h>

#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <utility>

#include <spdlog/logger.h>
#if defined(__ANDROID__)
#include <spdlog/sinks/android_sink.h>
#elif defined(__EMSCRIPTEN__)
#include <spdlog/sinks/stdout_sinks.h>
#else
#include <spdlog/sinks/stdout_color_sinks.h>
#endif
#ifndef __EMSCRIPTEN__
#include <spdlog/sinks/basic_file_sink.h>
#endif

namespace ladybyte::core::io::logging {
	namespace {
		spdlog::level::level_enum severity(LogLevel level) noexcept {
			switch (level) {
				case LogLevel::Trace:
					return spdlog::level::trace;
				case LogLevel::Debug:
					return spdlog::level::debug;
				case LogLevel::Info:
					return spdlog::level::info;
				case LogLevel::Warning:
					return spdlog::level::warn;
				case LogLevel::Error:
					return spdlog::level::err;
				case LogLevel::Critical:
					return spdlog::level::critical;
				case LogLevel::Off:
					return spdlog::level::off;
			}
			return spdlog::level::off;
		}
	}  // namespace

	struct Logger::Impl {
		std::atomic_bool active{true};
		spdlog::logger backend;

		Impl(std::string name, const LogConfig& config)
		    : backend(std::move(name)) {
			using namespace spdlog::sinks;
			if (config.console) {
#if defined(__ANDROID__)
				backend.sinks().push_back(std::make_shared<android_sink_mt>("Ladybyte"));
#elif defined(__EMSCRIPTEN__)
				backend.sinks().push_back(std::make_shared<stdout_sink_mt>());
#else
				backend.sinks().push_back(std::make_shared<stdout_color_sink_mt>());
#endif
			}
#ifndef __EMSCRIPTEN__
			if (!config.file.empty()) {
				backend.sinks().push_back(std::make_shared<basic_file_sink_mt>(config.file));
			}
#endif
			backend.set_pattern(config.showSource ? "[%T.%e] [%n] [%^%l%$] [%s:%#] %v"
			                                      : "[%T.%e] [%n] [%^%l%$] %v");
			backend.set_level(severity(config.level));
			backend.flush_on(spdlog::level::err);
		}
	};

	// Own only this session's loggers. The process registry may belong to a
	// host.
	struct LoggingSession {
		LogConfig defaults;
		std::map<std::string, std::shared_ptr<Logger::Impl>, std::less<>> loggers;

		Logger lookup(std::string_view name, const LogConfig* config) {
			if (auto it = loggers.find(name); it != loggers.end()) {
				return Logger(it->second);
			}
			if (!config || name.empty()) {
				return {};
			}
#ifdef __EMSCRIPTEN__
			if (!config->file.empty()) {
				return {};
			}
#endif
			auto value = std::make_shared<Logger::Impl>(std::string(name), *config);
			loggers.emplace(name, value);
			return Logger(value);
		}
	};

	namespace {
		std::mutex lifecycle;
		std::unique_ptr<LoggingSession> session;
	}  // namespace

	bool initializeLogging(const LogConfig& defaults) noexcept try {
		std::lock_guard lock(lifecycle);
		if (session) {
			return true;
		}
		auto next = std::make_unique<LoggingSession>();
		next->defaults = defaults;
		if (!next->lookup("Ladybyte", &defaults) || !next->lookup("Application", &defaults)) {
			return false;
		}
		session = std::move(next);
		return true;
	} catch (...) {
		return false;
	}

	void shutdownLogging() noexcept {
		std::lock_guard lock(lifecycle);
		if (session) {
			for (auto& [name, value] : session->loggers) {
				value->active = false;
			}
		}
		session.reset();
	}

	Logger getLogger(std::string_view name) noexcept {
		std::lock_guard lock(lifecycle);
		return session ? session->lookup(name, nullptr) : Logger{};
	}

	Logger createLogger(std::string_view name) noexcept try {
		std::lock_guard lock(lifecycle);
		return session ? session->lookup(name, &session->defaults) : Logger{};
	} catch (...) {
		return {};
	}

	Logger createLogger(std::string_view name, const LogConfig& config) noexcept try {
		std::lock_guard lock(lifecycle);
		return session ? session->lookup(name, &config) : Logger{};
	} catch (...) {
		return {};
	}

	LogLevel LogConfig::defaultLevel() noexcept {
#ifdef NDEBUG
		return LogLevel::Info;
#else
		return LogLevel::Trace;
#endif
	}

	Logger::operator bool() const noexcept {
		auto value = impl_.lock();
		return value && value->active;
	}

	bool Logger::enabled(LogLevel level) const noexcept {
		auto value = impl_.lock();
		return value && value->active && severity(level) != spdlog::level::off &&
		       value->backend.should_log(severity(level));
	}

	void Logger::setLevel(LogLevel level) const noexcept {
		if (auto value = impl_.lock(); value && value->active) {
			value->backend.set_level(severity(level));
		}
	}

	void Logger::flush() const noexcept try {
		if (auto value = impl_.lock(); value && value->active) {
			value->backend.flush();
		}
	} catch (...) {
	}

	void Logger::write(LogLevel level,
	                   std::string_view message,
	                   std::source_location where) const noexcept try {
		if (auto value = impl_.lock();
		    value && value->active && severity(level) != spdlog::level::off) {
			value->backend.log(
			    {where.file_name(), static_cast<int>(where.line()), where.function_name()},
			    severity(level),
			    spdlog::string_view_t(message.data(), message.size()));
		}
	} catch (...) {
	}

}  // namespace ladybyte::core::io::logging
