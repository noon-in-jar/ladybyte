#include "../../test_thread.h"
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <ladybyte/app/application.h>
using namespace ladybyte::app;
using namespace std::chrono_literals;

TEST_CASE("Headless windows synchronize input and lifecycle before routing",
		  "[events]") {
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	auto a = app.open({.backend = WindowBackend::Headless});
	auto b = app.open({.backend = WindowBackend::Headless});
	REQUIRE(a != b);
	auto q		  = app.publisher();
	int	 releases = 0;
	auto sub	  = app.events().subscribe([&](const Event &e) {
		if (e.metadata.synthetic && e.get<KeyReleased>()) {
			CHECK(app.input().state(e.metadata.window, e.metadata.device).keys.down.empty());
			++releases;
		}
	});
	q->publish({KeyPressed{4}, {a, ladybyte::platform::DeviceId{8}}});
	q->publish({KeyReleased{4}, {a, ladybyte::platform::DeviceId{8}}});
	q->publish({KeyPressed{4}, {b, ladybyte::platform::DeviceId{8}}});
	REQUIRE(app.frame());
	CHECK(app.input()
			  .state(a, ladybyte::platform::DeviceId{8})
			  .keys.pressed.contains(4));
	CHECK(app.input()
			  .state(a, ladybyte::platform::DeviceId{8})
			  .keys.released.contains(4));
	CHECK(app.window(b)->surface);
	q->publish({WindowUnfocused{}, {b}});
	const auto retired = app.window(a)->surfaceIdentity;
	q->publish({SurfaceDestroyed{retired}, {a}});
	q->publish({ApplicationSuspended{}});
	REQUIRE(app.frame());
	CHECK(releases == 1);
	CHECK_FALSE(app.window(a)->surface);
	CHECK(app.lifecycle() == Lifecycle::suspended);
	q->publish(
		{SurfaceCreated{ladybyte::platform::SurfaceId{retired.value + 1}},
		 {a}});
	q->publish({ApplicationResumed{}});
	q->publish({WindowCloseRequested{}, {b}});
	REQUIRE(app.frame());
	CHECK(app.window(a)->surface);
	CHECK(app.lifecycle() == Lifecycle::running);
	REQUIRE(app.frame());
	CHECK_FALSE(app.window(b));
	TestThread worker([q] { q->publish({ApplicationQuitRequested{}}); });
	CHECK(app.run(Execution::eventDriven, {}, 1s));
	CHECK(q->closed());
}

TEST_CASE(
	"Input routing recovers contacts, capture and disconnected controllers",
	"[events]") {
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	CHECK_FALSE(app.start());
	auto q	= app.publisher();
	auto id = app.open({.backend = WindowBackend::Headless});
	CHECK(capabilities(app.backend(id)).blockingWait);
	CHECK_FALSE(capabilities(app.backend(id)).native);
	CHECK_FALSE(app.keyboardVisible(id, true));
	q->publish({MouseButtonPressed{}, {id, ladybyte::platform::DeviceId{1}}});
	q->publish(
		{MouseMoved{{4, 5}, {2, -2}}, {id, ladybyte::platform::DeviceId{1}}});
	q->publish({TouchStarted{ladybyte::platform::TouchId{55}},
				{id, ladybyte::platform::DeviceId{2}}});
	q->publish({GamepadConnected{}, {{}, ladybyte::platform::DeviceId{3}}});
	q->publish({GamepadAxisChanged{Axis::LeftTrigger, -1},
				{{}, ladybyte::platform::DeviceId{3}}});
	q->publish(
		{GamepadButtonPressed{1}, {{}, ladybyte::platform::DeviceId{3}}});
	REQUIRE(app.frame());
	CHECK(app.input().state(id, ladybyte::platform::DeviceId{1}).movement.y ==
		  -2);
	CHECK(app.input()
			  .state({}, ladybyte::platform::DeviceId{3})
			  .axes.at(Axis::LeftTrigger) == 0);
	q->publish({MouseCaptureLost{}, {id, ladybyte::platform::DeviceId{1}}});
	q->publish({GamepadDisconnected{}, {{}, ladybyte::platform::DeviceId{3}}});
	REQUIRE(app.frame());
	CHECK(app.input()
			  .state(id, ladybyte::platform::DeviceId{1})
			  .mouse.released.contains(Button::Left));
	CHECK(app.input()
			  .state(id, ladybyte::platform::DeviceId{2})
			  .contacts.contains(ladybyte::platform::TouchId{55}));
	CHECK_FALSE(
		app.input().state({}, ladybyte::platform::DeviceId{3}).connected);
	CHECK(app.input()
			  .state({}, ladybyte::platform::DeviceId{3})
			  .gamepad.released.contains(1));
	q->publish({WindowUnfocused{}, {id}});
	REQUIRE(app.frame());
	CHECK(app.input()
			  .state(id, ladybyte::platform::DeviceId{2})
			  .contacts.empty());
}
TEST_CASE("Removing a tracked input device cancels only its contacts", "[events]") {
	using ladybyte::platform::DeviceConnected;
	using ladybyte::platform::DeviceDisconnected;
	using ladybyte::platform::DeviceType;
	using ladybyte::platform::TouchId;
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	const auto window = app.open({.backend = WindowBackend::Headless});
	REQUIRE(window);
	const auto queue = app.publisher();
	const DeviceId first{17}, second{19};
	queue->publish({DeviceConnected{DeviceType::Touch}, {{}, first}});
	queue->publish({TouchStarted{TouchId{1}}, {window, first}});
	queue->publish({TouchStarted{TouchId{2}}, {window, second}});
	REQUIRE(app.frame());
	CHECK(app.input().state({}, first).connected);
	CHECK(app.input().state(window, first).contacts.contains(TouchId{1}));

	queue->publish({DeviceDisconnected{DeviceType::Touch}, {{}, first}});
	REQUIRE(app.frame());
	CHECK_FALSE(app.input().state({}, first).connected);
	CHECK_FALSE(app.input().state(window, first).connected);
	CHECK(app.input().state(window, first).contacts.empty());
	CHECK(app.input().state(window, second).contacts.contains(TouchId{2}));
}

TEST_CASE("Scheduled work and deferred publication drive idle frames",
		  "[events]") {
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	auto q	 = app.publisher();
	auto sub = app.events().subscribe<ApplicationStarted>([&](auto &) {
		CHECK_FALSE(app.frame());
		q->publish({ApplicationResumed{}});
	});
	REQUIRE(app.frame());
	CHECK(q->size() == 1);
	REQUIRE(app.frame());
	CHECK(app.lifecycle() == Lifecycle::running);
	bool fired = false;
	REQUIRE(app.schedule(2ms, [&] {
		fired = true;
		q->publish({ApplicationQuitRequested{}});
	}));
	REQUIRE(app.frame({}, 1s));
	CHECK(fired);
	CHECK_FALSE(app.frame());
	CHECK(app.lifecycle() == Lifecycle::terminated);
}
TEST_CASE("Headless close cancellation and capability reporting", "[events]") {
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	auto id = app.open({.backend = WindowBackend::Headless});
	REQUIRE(app.features(id).closeCancellation);
	CHECK_FALSE(app.features(id).keyboard);
	auto cancel = app.events().subscribe<WindowCloseRequested>(
		[](auto &, DispatchContext &c) { CHECK(c.preventDefault()); });
	app.publisher()->publish({WindowCloseRequested{}, {id}});
	REQUIRE(app.frame());
	CHECK(app.backend(id) == WindowBackend::Headless);
	cancel.reset();
	app.publisher()->publish({WindowCloseRequested{}, {id}});
	REQUIRE(app.frame());
	CHECK(app.backend(id) == WindowBackend::Automatic);
	CHECK_FALSE(app.features(id).closeCancellation);
}

TEST_CASE("Repeated shutdown leaves producers with a closed queue",
		  "[events]") {
	ladybyte::platform::Context platform;
	for (int i = 0; i < 50; ++i) {
		auto app = std::make_unique<Application>(platform);
		REQUIRE(app->start());
		auto q = app->publisher();
		for (int j = 0; j < 20; ++j) {
			auto id = app->open({.backend = WindowBackend::Headless});
			REQUIRE(app->close(id));
		}
		REQUIRE(app->frame());
		TestThread worker([q] {
			for (int j = 0; j < 100; ++j)
				q->publish({MouseMoved{}});
		});
		app.reset();
		CHECK(q->closed());
	}
}


TEST_CASE("Continuous execution supplies elapsed time and drains quit", "[events]") {
	ladybyte::platform::Context platform;
	Application app{platform};
	REQUIRE(app.start());
	REQUIRE(app.open({.backend = WindowBackend::Headless}));

	int frames = 0;
	REQUIRE(app.run(Execution::continuous, [&](auto elapsed) {
		CHECK(elapsed >= 0);
		if (++frames == 2)
			CHECK(app.publisher()->publish({ApplicationQuitRequested{}}) ==
				  Publication::Published);
	}));
	CHECK(frames == 2);
	CHECK(app.lifecycle() == Lifecycle::terminated);
}

TEST_CASE("Application requires an initialized platform context", "[events]") {
	ladybyte::platform::Context platform;
	REQUIRE(platform.is_initialized());
	ladybyte::platform::Context duplicate;
	Application unavailable{duplicate};
	CHECK_FALSE(unavailable.start());
	CHECK(unavailable.run() == EXIT_FAILURE);
	{
		Application app{platform};
		REQUIRE(app.start());
		REQUIRE(app.open({.backend = WindowBackend::Headless}));
	}
	Application next{platform};
	REQUIRE(next.schedule(Nanoseconds::zero(), [&] {
		CHECK(next.publisher()->publish({ApplicationQuitRequested{}}) ==
			  Publication::Published);
	}));
	CHECK(next.run() == EXIT_SUCCESS);
}
