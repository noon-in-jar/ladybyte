#include <catch2/catch_test_macros.hpp>
#include <ladybyte/core/io/logging.h>
#include <ladybyte/core/io/logging/log_id.h>

#include "../../../../test_thread.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <fstream>

using namespace ladybyte::core::io::logging;

struct CountFormats {
	int &calls;
};

template<>
struct std::formatter<CountFormats> : std::formatter<int> {
	auto format(CountFormats value, std::format_context &context) const {
		return std::formatter<int>::format(++value.calls, context);
	}
};

namespace {
	struct Session {
		~Session() {
			shutdownLogging();
		}
	};

	std::string readLog(const char *file) {
		std::ifstream stream(file);
		return {std::istreambuf_iterator<char>(stream), {}};
	}
} // namespace

TEST_CASE("Logging sessions own named handles") {
	Session cleanup;
	shutdownLogging();
	auto missing = getLogger();
	missing.info("ignored");
	missing.flush();
	REQUIRE_FALSE(missing);
	REQUIRE_FALSE(createLogger("early"));
	REQUIRE(initializeLogging({.level = LogLevel::Warning, .console = false}));
	REQUIRE(initializeLogging());
	REQUIRE(getLogger("Ladybyte"));
	REQUIRE(getLogger("Application"));
	REQUIRE_FALSE(getLogger().enabled(LogLevel::Info));
	int calls = 0;
	getLogger().debug("{}", CountFormats{calls});
	REQUIRE(calls == 0);
	getLogger().warning("{}", CountFormats{calls});
	REQUIRE(calls == 1);
	REQUIRE_FALSE(getLogger("Audio"));
	auto audio = createLogger("Audio");
	REQUIRE(audio.enabled(LogLevel::Warning));
	getLogger("Audio").setLevel(LogLevel::Off);
	REQUIRE_FALSE(audio.enabled(LogLevel::Critical));
	REQUIRE_FALSE(createLogger("Audio").enabled(LogLevel::Off));
	shutdownLogging();
	shutdownLogging();
	audio.critical("ignored");
	REQUIRE_FALSE(audio);
	REQUIRE(initializeLogging());
	REQUIRE(createLogger("Audio"));
	REQUIRE_FALSE(audio);
}

#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
TEST_CASE("Concurrent shutdown retires handles across restart") {
	Session cleanup;
	REQUIRE(initializeLogging({.console = false}));
	auto			 old = getLogger();
	std::atomic_bool started{false};
	TestThread		 writer([&](const std::atomic_bool &stop) {
		while (!stop.load()) {
			old.info("old session");
			started = true;
			getLogger().flush();
		}
	});
	while (!started)
		std::this_thread::yield();
	shutdownLogging();
	REQUIRE(initializeLogging({.console = false}));
	REQUIRE_FALSE(old);
	REQUIRE(getLogger());
}
#endif

#ifndef __EMSCRIPTEN__
TEST_CASE(
	"Window diagnostics preserve the full numeric ID without std::format") {
	Session		cleanup;
	const char *file = "ladybyte-window-id.log";
	std::remove(file);
	REQUIRE(initializeLogging({.console = false, .file = file}));
	ladybyte::core::io::logging::logId(LogLevel::Info, "Window ", UINT64_MAX);
	getLogger("Ladybyte").flush();
	REQUIRE(readLog(file).contains("Window 18446744073709551615"));
	shutdownLogging();
	std::remove(file);
}

TEST_CASE("Logging filters, formats and flushes to a configured file") {
	Session		cleanup;
	const char *file = "ladybyte-output.log";
	std::remove(file);
	REQUIRE_FALSE(initializeLogging({.console = false, .file = "."}));
	REQUIRE_FALSE(getLogger());
	REQUIRE(initializeLogging());
	auto log = createLogger("Render", {.level	   = LogLevel::Info,
									   .console	   = false,
									   .file	   = file,
									   .showSource = true});
	REQUIRE(log);
	log.trace("hidden");
	log.debug("hidden {}", 1);
	log.log(LogLevel::Off, "hidden");
	log.info("frame {:03}", 7);
	log.flush();
	auto output = readLog(file);
	REQUIRE(output.find("[Render] [info] [test_logging.cpp:") != std::string::npos);
	REQUIRE(output.find("frame 007") != std::string::npos);
	REQUIRE(output.find("hidden") == std::string::npos);
	log.setLevel(LogLevel::Debug);
	log.log(LogLevel::Debug, "value {}", 42);
	log.warning("warning");
	log.error("failed");
	output = readLog(file);
	REQUIRE(output.find("value 42") != std::string::npos);
	REQUIRE(output.find("failed") != std::string::npos);
	log.critical("critical message");
	REQUIRE(readLog(file).find("critical message") != std::string::npos);
	shutdownLogging();
	std::remove(file);
}

TEST_CASE("Concurrent writers share a logger") {
	Session		cleanup;
	const char *file = "ladybyte-workers.log";
	std::remove(file);
	REQUIRE(initializeLogging({.console = false, .file = file}));
	{
		TestThread workers[4];
		for (auto &worker: workers)
			worker = TestThread([] {
				auto logger = createLogger("Worker");
				for (int i = 0; i < 100; ++i)
					logger.info("job {}", i);
			});
	}
	shutdownLogging();
	auto output = readLog(file);
	REQUIRE(std::count(output.begin(), output.end(), '\n') == 400);
	std::remove(file);
}
#endif
