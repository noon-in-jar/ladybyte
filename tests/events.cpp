#include <catch2/catch_test_macros.hpp>
#include <ladybyte/core/events.h>
#include <thread>
using namespace ladybyte::core;
using namespace std::chrono_literals;
TEST_CASE("Owned events and adjacent coalescing", "[events]") {
	EventQueue	queue(2, true);
	std::string text = "日本語";
	queue.publish({TextInput{text}});
	text.clear();
	queue.publish({MouseMoved{{1, 1}, {1, 1}}, 1});
	CHECK(queue.publish({MouseMoved{{3, 1}, {2, 0}}, 1}) ==
		  Publication::merged);
	CHECK(queue.publish({MouseMoved{}, 2}) == Publication::full);
	auto batch = queue.take();
	REQUIRE(batch.size() == 2);
	CHECK(batch[0].category() == Category::Text);
	CHECK(batch[0].get<TextInput>()->text == "日本語");
	CHECK(batch[1].sequence == 3);
	CHECK(batch[1].timestamp >= batch[0].timestamp);
	CHECK(batch[1].get<MouseMoved>()->delta.x == 3);
}
TEST_CASE("Concurrent producers serialize publication", "[events]") {
	EventQueue q;
	auto	   producer = [&] {
		for (int i = 0; i < 5000; i++)
			q.publish({KeyRepeated{}});
	};
	{
		std::jthread a(producer), b(producer), c(producer);
	}
	REQUIRE(q.size() == 15000);
	for (unsigned i = 1; i <= 15000; i++)
		REQUIRE(q.pop()->sequence == i);
	q.wake();
	CHECK(q.wait(0ns));
	std::jthread stop([&] { q.shutdown(); });
	CHECK_FALSE(q.wait(1s));
	CHECK(q.publish({KeyReleased{}}) == Publication::closed);
}
TEST_CASE("Routing snapshot respects removal and cancellation", "[events]") {
	Dispatcher	 d;
	Subscription later;
	int			 calls = 0;
	auto		 a	   = d.subscribe<WindowCloseRequested>(
		[&](auto &, DispatchContext &c) {
			later.reset();
			CHECK_FALSE(d.dispatch({KeyPressed{}}));
			c.markHandled();
			CHECK(c.preventDefault());
			++calls;
		},
		{Stage::filter, Category::Window, 2, 3});
	later	= d.subscribe([&](auto &) { FAIL(); });
	auto ui = d.subscribe(
		[&](auto &, DispatchContext &c) {
			CHECK(c.handled());
			c.stopPropagation();
			++calls;
		},
		{Stage::ui});
	auto result = d.dispatch({WindowCloseRequested{}, 2, 3}, true);
	REQUIRE(result);
	CHECK(result->prevented());
	CHECK(calls == 2);
}

#include <ladybyte/app/application.h>
using namespace ladybyte::app;
TEST_CASE("Headless windows synchronize input and lifecycle before routing",
		  "[events]") {
	Application app;
	REQUIRE(app.start());
	auto a = app.open({.backend = WindowBackend::Headless});
	auto b = app.open({.backend = WindowBackend::Headless});
	REQUIRE(a != b);
	auto q		  = app.publisher();
	int	 releases = 0;
	auto sub	  = app.events().subscribe([&](const Event &e) {
		if (e.synthetic && e.get<KeyReleased>()) {
			CHECK(app.input().state(e.window, e.device).keys.down.empty());
			++releases;
		}
	});
	q->publish({KeyPressed{4}, a, 8});
	q->publish({KeyReleased{4}, a, 8});
	q->publish({KeyPressed{4}, b, 8});
	REQUIRE(app.frame());
	CHECK(app.input().state(a, 8).keys.pressed.contains(4));
	CHECK(app.input().state(a, 8).keys.released.contains(4));
	CHECK(app.window(b)->surface);
	q->publish({WindowUnfocused{}, b});
	q->publish({SurfaceDestroyed{}, a});
	q->publish({ApplicationSuspended{}});
	REQUIRE(app.frame());
	CHECK(releases == 1);
	CHECK_FALSE(app.window(a)->surface);
	CHECK(app.lifecycle() == Lifecycle::suspended);
	q->publish({SurfaceCreated{}, a});
	q->publish({ApplicationResumed{}});
	q->publish({WindowCloseRequested{}, b});
	REQUIRE(app.frame());
	CHECK(app.window(a)->surface);
	CHECK(app.lifecycle() == Lifecycle::running);
	REQUIRE(app.frame());
	CHECK_FALSE(app.window(b));
	std::jthread worker([q] { q->publish({ApplicationQuitRequested{}}); });
	CHECK(app.run(Execution::eventDriven, {}, 1s));
	CHECK(q->closed());
}

TEST_CASE("Queue boundaries preserve semantics and release allocator storage",
		  "[events]") {
	memory::System storage;
	{
		EventQueue q(0, true, &storage);
		q.publish({TouchMoved{5}, 1, 2});
		q.publish({TouchMoved{6}, 1, 2});
		q.publish({TouchMoved{6}, 2, 2});
		q.publish({TouchMoved{6}, 2, 3});
		q.publish({MouseScrolled{{1, 2}}});
		q.publish({MouseScrolled{{1, 2}, ScrollUnit::pixels}});
		q.publish({MouseScrolled{{1, 2}, ScrollUnit::pixels}});
		q.publish({WindowResized{1, 1}});
		q.publish({WindowResized{2, 2}});
		q.publish({FramebufferResized{3, 3}});
		q.publish({FramebufferResized{4, 4}});
		CHECK(q.stats().merged == 3);
		CHECK(q.stats().peak == 8);
		CHECK(q.take(6).back().get<MouseScrolled>()->delta.y == 4);
		CHECK(q.pop()->get<WindowResized>()->width == 2);
		q.clear();
		CHECK(q.size() == 0);
	}
	CHECK(storage.stats().active == 0);
	CHECK(storage.stats().allocations > 0);
}
TEST_CASE("Dispatcher handles additions, lifetime and shutdown", "[events]") {
	Dispatcher	 d;
	int			 calls = 0;
	Subscription added;
	{
		auto removed = d.subscribe([&](auto &) { FAIL(); });
	}
	auto a = d.subscribe([&](auto &, DispatchContext &c) {
		CHECK_FALSE(c.preventDefault());
		if (!calls)
			added = d.subscribe([&](auto &) {
				++calls;
				d.shutdown();
			});
		++calls;
	});
	d.dispatch({KeyPressed{}}, true);
	CHECK(calls == 1);
	d.dispatch({KeyPressed{}});
	CHECK(calls == 3);
	CHECK_FALSE(d.dispatch({KeyPressed{}}));
}
TEST_CASE(
	"Input routing recovers contacts, capture and disconnected controllers",
	"[events]") {
	Application app;
	REQUIRE(app.start());
	CHECK_FALSE(app.start());
	auto q	= app.publisher();
	auto id = app.open({.backend = WindowBackend::Headless});
	CHECK(capabilities(app.backend(id)).blockingWait);
	CHECK_FALSE(capabilities(app.backend(id)).native);
	CHECK_FALSE(app.keyboardVisible(id, true));
	q->publish({MouseButtonPressed{}, id, 1});
	q->publish({MouseMoved{{4, 5}, {2, -2}}, id, 1});
	q->publish({TouchStarted{55}, id, 2});
	q->publish({GamepadConnected{}, 0, 3});
	q->publish({GamepadAxisChanged{Axis::leftTrigger, -1}, 0, 3});
	q->publish({GamepadButtonPressed{1}, 0, 3});
	REQUIRE(app.frame());
	CHECK(app.input().state(id, 1).movement.y == -2);
	CHECK(app.input().state(0, 3).axes.at(Axis::leftTrigger) == 0);
	q->publish({MouseCaptureLost{}, id, 1});
	q->publish({GamepadDisconnected{}, 0, 3});
	REQUIRE(app.frame());
	CHECK(app.input().state(id, 1).mouse.released.contains(Button::left));
	CHECK(app.input().state(id, 2).contacts.contains(55));
	CHECK_FALSE(app.input().state(0, 3).connected);
	CHECK(app.input().state(0, 3).gamepad.released.contains(1));
	q->publish({WindowUnfocused{}, id});
	REQUIRE(app.frame());
	CHECK(app.input().state(id, 2).contacts.empty());
}
TEST_CASE("Scheduled work and deferred publication drive idle frames",
		  "[events]") {
	Application app;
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
TEST_CASE("Repeated shutdown leaves producers with a closed queue",
		  "[events]") {
	for (int i = 0; i < 50; ++i) {
		auto app = std::make_unique<Application>();
		REQUIRE(app->start());
		auto q = app->publisher();
		for (int j = 0; j < 20; ++j) {
			auto id = app->open({.backend = WindowBackend::Headless});
			REQUIRE(app->close(id));
		}
		REQUIRE(app->frame());
		std::jthread worker([q] {
			for (int j = 0; j < 100; ++j)
				q->publish({MouseMoved{}});
		});
		app.reset();
		CHECK(q->closed());
	}
}

TEST_CASE("A producer can wake a waiting consumer before or during wait",
		  "[events]") {
	EventQueue		 q;
	std::atomic_uint consumed{};
	std::jthread	 producer([&](std::stop_token stop) {
		for (unsigned i = 0; i < 500; ++i) {
			while (consumed.load() != i) {
				if (stop.stop_requested())
					return;
				std::this_thread::yield();
			}
			q.publish({KeyPressed{i}});
		}
	});
	for (unsigned i = 0; i < 500; ++i) {
		REQUIRE(q.wait(2s));
		auto e = q.pop();
		REQUIRE(e);
		REQUIRE(e->get<KeyPressed>()->physical == i);
		++consumed;
	}
}

TEST_CASE("Headless close cancellation and capability reporting", "[events]") {
	Application app;
	REQUIRE(app.start());
	auto id = app.open({.backend = WindowBackend::Headless});
	REQUIRE(app.features(id).closeCancellation);
	CHECK_FALSE(app.features(id).keyboard);
	auto cancel = app.events().subscribe<WindowCloseRequested>(
		[](auto &, DispatchContext &c) { CHECK(c.preventDefault()); });
	app.publisher()->publish({WindowCloseRequested{}, id});
	REQUIRE(app.frame());
	CHECK(app.backend(id) == WindowBackend::Headless);
	cancel.reset();
	app.publisher()->publish({WindowCloseRequested{}, id});
	REQUIRE(app.frame());
	CHECK(app.backend(id) == WindowBackend::Automatic);
	CHECK_FALSE(app.features(id).closeCancellation);
}
