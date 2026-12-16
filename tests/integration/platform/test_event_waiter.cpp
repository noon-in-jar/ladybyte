#include <ladybyte/platform/execution.h>

#include <array>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::platform;

TEST_CASE("EventWaiter follows desktop backend availability", "[platform][wait]") {
	EventQueue events;
	Context platform;
	EventWaiter waiter(platform, events);
	const bool desktop = capabilities(WindowBackend::Win32).blockingWait ||
	                     capabilities(WindowBackend::Cocoa).blockingWait ||
	                     capabilities(WindowBackend::Wayland).blockingWait ||
	                     capabilities(WindowBackend::X11).blockingWait;
	REQUIRE(static_cast<bool>(waiter) == desktop);
	if (desktop) {
		REQUIRE(events.publish({KeyPressed{44}}) == Publication::Published);
		CHECK(waiter.wait(Nanoseconds::zero(), {}));
		CHECK(events.size() == 1);
		events.take();
		events.shutdown();
		CHECK(waiter.wait(Nanoseconds::zero(), {}));
	} else {
		CHECK_FALSE(waiter.wait(Nanoseconds::zero(), {}));
	}
}

TEST_CASE("EventWaiter rejects invalid windows even with pending events", "[platform][wait]") {
	EventQueue events;
	EventQueue other;
	Context platform;
	EventWaiter waiter(platform, events);
	Window detached{platform};
	Window foreign{platform};
	REQUIRE(foreign.open({.backend = WindowBackend::Headless}, other));
	REQUIRE(events.publish({KeyPressed{44}}) == Publication::Published);

	CHECK_FALSE(waiter.wait(Nanoseconds::zero(), std::array<Window*, 1>{nullptr}));
	CHECK_FALSE(waiter.wait(Nanoseconds::zero(), std::array{&detached}));
	CHECK_FALSE(waiter.wait(Nanoseconds::zero(), std::array{&foreign}));
	CHECK(events.size() == 1);
}
