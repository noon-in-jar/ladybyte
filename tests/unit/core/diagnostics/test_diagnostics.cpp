#include <catch2/catch_test_macros.hpp>
#include <ladybyte/core/diagnostics.h>

using namespace ladybyte::core;
using namespace ladybyte::core::diagnostics;

namespace {
	struct Observation {
		bool			  load{};
		bool			  function{};
		int				  calls{};
		time::TimePoint	  start{};
		time::Nanoseconds duration{};
		std::thread::id	  thread;
	};

	void countEvent(const ProfileEvent &event, void *data) noexcept {
		auto &seen	  = *static_cast<Observation *>(data);
		seen.load	  = event.name == "load";
		seen.function = event.name == "profiledFunction";
		++seen.calls;
		seen.start	  = event.start;
		seen.duration = event.duration;
		seen.thread	  = event.thread;
		LADYBYTE_PROFILE_SCOPE("nested callback");
	}

	void profiledFunction() {
		LADYBYTE_PROFILE_FUNCTION();
	}
} // namespace

TEST_CASE("Scope profiling records monotonic timings on the emitting thread") {
	Observation seen;
	setProfileSink(countEvent, &seen);
	const bool enabled = profilingEnabled();
	const auto before  = time::now();
	{
		LADYBYTE_PROFILE_SCOPE("load");
	}
	const auto scope = seen;
	profiledFunction();
	setProfileSink(nullptr);

	REQUIRE_FALSE(profilingEnabled());
	REQUIRE(enabled == (LADYBYTE_ENABLE_PROFILING != 0));
	if (enabled) {
		REQUIRE(scope.load);
		REQUIRE(scope.start >= before);
		REQUIRE(scope.duration >= time::Nanoseconds::zero());
		REQUIRE(scope.thread == std::this_thread::get_id());
		REQUIRE(seen.function);
		REQUIRE(seen.calls == 2);
	} else {
		REQUIRE(seen.calls == 0);
	}
}

TEST_CASE("Sanitizer metadata includes configured instrumentation") {
	const auto				   info		  = sanitizerInfo();
	constexpr std::string_view configured = LADYBYTE_TEST_SANITIZERS;
	if (configured.find("address") != std::string_view::npos)
		REQUIRE(info.address);
	if (configured.find("thread") != std::string_view::npos)
		REQUIRE(info.thread);
	if (configured.find("undefined") != std::string_view::npos)
		REQUIRE(info.undefinedBehavior);
	if (configured.find("memory") != std::string_view::npos)
		REQUIRE(info.memory);
	if (configured.find("leak") != std::string_view::npos)
		REQUIRE(info.leak);
}
