#include <ladybyte/core/time.h>

#include <thread>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::core::time;
using namespace std::chrono_literals;

TEST_CASE("Stopwatch keeps elapsed time across stops and starts") {
	Stopwatch watch;
	REQUIRE_FALSE(watch.running());
	REQUIRE(watch.elapsed() == 0ns);

	watch.start();
	REQUIRE(watch.running());
	std::this_thread::sleep_until(now() + 1ms);
	watch.start();
	watch.stop();
	const auto first = watch.elapsed();
	REQUIRE(first >= 1ms);
	REQUIRE_FALSE(watch.running());
	REQUIRE(watch.elapsed() == first);

	watch.start();
	std::this_thread::sleep_until(now() + 1ms);
	watch.stop();
	REQUIRE(watch.elapsed() >= first + 1ms);

	watch.restart();
	REQUIRE(watch.running());
	watch.reset();
	REQUIRE_FALSE(watch.running());
	REQUIRE(watch.elapsed() == 0ns);
}

TEST_CASE("Timer pauses, resumes and resets a countdown") {
	Timer timer(1h);
	REQUIRE(timer.duration() == 1h);
	REQUIRE(timer.remaining() == 1h);
	REQUIRE(timer.elapsed() == 0ns);
	REQUIRE_FALSE(timer.running());
	REQUIRE_FALSE(timer.expired());

	timer.resume();
	REQUIRE_FALSE(timer.running());
	timer.start();
	REQUIRE(timer.running());
	std::this_thread::sleep_until(now() + 1ms);
	timer.pause();
	const auto elapsed = timer.elapsed();
	REQUIRE(elapsed >= 1ms);
	REQUIRE_FALSE(timer.running());
	REQUIRE(timer.remaining() == 1h - elapsed);

	timer.start();
	REQUIRE_FALSE(timer.running());
	REQUIRE(timer.elapsed() == elapsed);
	timer.resume();
	REQUIRE(timer.running());
	REQUIRE(timer.elapsed() >= elapsed);

	timer.reset();
	REQUIRE_FALSE(timer.running());
	REQUIRE(timer.remaining() == 1h);
	timer.restart();
	REQUIRE(timer.running());
}

TEST_CASE("Timer expires at its duration and clamps elapsed time") {
	Timer timer(1ms);
	timer.start();
	std::this_thread::sleep_until(now() + 1ms);
	REQUIRE(timer.expired());
	REQUIRE_FALSE(timer.running());
	REQUIRE(timer.remaining() == 0ns);
	REQUIRE(timer.elapsed() == 1ms);

	timer.resume();
	REQUIRE_FALSE(timer.running());
	timer.reset();
	REQUIRE_FALSE(timer.expired());

	Timer immediate(-1ns);
	REQUIRE(immediate.duration() == 0ns);
	REQUIRE_FALSE(immediate.expired());
	immediate.start();
	REQUIRE(immediate.expired());
	REQUIRE_FALSE(immediate.running());
}
