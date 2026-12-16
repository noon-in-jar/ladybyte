#include <ladybyte/platform.h>

#include <limits>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::platform;

TEST_CASE("Context routes an owning FIFO across windows", "[platform][event-loop]") {
	Context context;
	Window first{context}, second{context};
	REQUIRE(first.open({.width = 320, .backend = WindowBackend::Headless}));
	REQUIRE(second.open({.width = 640, .backend = WindowBackend::Headless}));
	const auto oldId = first.id();
	REQUIRE(oldId != second.id());
	REQUIRE(context.pollEvents() == EventLoopResult::Succeeded);
	REQUIRE(first.state().width == 0);

	Event event;
	REQUIRE(context.peekEvent(event));
	CHECK(event.metadata.sequence == 1);
	CHECK(first.state().width == 0);
	REQUIRE(context.nextEvent(event));
	CHECK(type(event) == EventType::WindowCreated);
	CHECK(scope(event) == EventScope::Window);
	CHECK(event.metadata.window == oldId);
	CHECK(!event.metadata.device);
	CHECK(event.metadata.timestamp <= ladybyte::core::time::now());
	CHECK(event.get<WindowResized>() == nullptr);
	CHECK(first.state().width == 320);
	CHECK(second.state().width == 0);

	first.close();
	REQUIRE(first.open({.width = 800, .backend = WindowBackend::Headless}));
	CHECK(first.id() != oldId);
	bool destroyed = false;
	auto sequence = event.metadata.sequence;
	auto timestamp = event.metadata.timestamp;
	while (context.nextEvent(event)) {
		CHECK(event.metadata.sequence == ++sequence);
		CHECK(event.metadata.timestamp >= timestamp);
		timestamp = event.metadata.timestamp;
		destroyed |= event.is<WindowDestroyed>() && event.metadata.window == oldId;
		if (event.metadata.window == oldId) {
			CHECK(first.state().width == 0);
		}
	}
	CHECK(destroyed);
	CHECK(first.state().width == 800);
	CHECK(second.state().width == 640);
	const auto stats = context.eventQueueStatistics();
	CHECK(stats.pending == 0);
	CHECK(stats.collected == sequence);
	CHECK(stats.dispatched == sequence);
	CHECK(stats.coalesced == 0);
}

TEST_CASE("Context dispatch defers new work and supports removal during a callback",
          "[platform][event-loop]") {
	EventSubscription saved;
	{
		Context context;
		Window window{context};
		REQUIRE(window.open({.backend = WindowBackend::Headless}));
		const auto id = window.id();

		struct ListenerState {
			Context& context;
			Window& window;
			EventSubscription self, late, removed;
			std::vector<EventType> received;
			bool stateApplied{}, liveWhenCreated{}, retiredWhenDestroyed{};
			bool recursiveRejected{}, manualRejected{};
		} data{context, window};

		data.self = context.subscribeEvents(
		    {.scope = EventScope::Window, .type = EventType::WindowCreated, .window = id},
		    [](const Event& event, void* opaque) {
			    auto& data = *static_cast<ListenerState*>(opaque);
			    data.stateApplied = data.window.state().width != 0;
			    data.liveWhenCreated =
			        data.context.findWindow(event.metadata.window) == &data.window;
			    data.self.reset();
			    data.removed.reset();
			    data.late = data.context.subscribeEvents(
			        {},
			        [](const Event& event, void* opaque) {
				        auto& data = *static_cast<ListenerState*>(opaque);
				        data.received.push_back(type(event));
				        if (event.is<WindowDestroyed>()) {
					        data.retiredWhenDestroyed =
					            !data.context.hasWindow(event.metadata.window);
				        }
			        },
			        opaque);
			    data.window.close();
			    data.recursiveRejected = data.context.dispatchEvents() == 0;
			    Event other;
			    data.manualRejected = !data.context.nextEvent(other);
		    },
		    &data);
		data.removed = context.subscribeEvents(
		    {},
		    [](const Event&, void* opaque) {
			    static_cast<ListenerState*>(opaque)->received.push_back(EventType::Unknown);
		    },
		    &data);
		saved = context.subscribeEvents({.window = WindowId{}}, [](const Event&, void*) {});
		REQUIRE(data.self.valid());
		CHECK(context.dispatchEvents() == 0);
		REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
		        EventLoopResult::Succeeded);
		CHECK(context.dispatchEvents() == 3);
		CHECK(data.received.empty());
		CHECK(data.stateApplied);
		CHECK(data.liveWhenCreated);
		CHECK(data.recursiveRejected);
		CHECK(data.manualRejected);
		CHECK_FALSE(data.self.valid());
		CHECK(context.dispatchEvents() == 2);
		CHECK(data.retiredWhenDestroyed);
		CHECK(data.received ==
		      std::vector{EventType::SurfaceDestroyed, EventType::WindowDestroyed});
	}
	CHECK_FALSE(saved.valid());
	saved.reset();
}

TEST_CASE("Context wakes before or during a wait with no windows", "[platform][event-loop]") {
	Context context;
	REQUIRE(context.is_initialized());
	CHECK(context.waitEventsTimeout(-1) == EventLoopResult::Failed);
	CHECK(context.waitEventsTimeout(std::numeric_limits<double>::infinity()) ==
	      EventLoopResult::Failed);
	CHECK(context.waitEventsTimeout(0) == EventLoopResult::Succeeded);
	if (!context.eventLoopCapabilities().blockingWait) {
		CHECK(context.waitEventsTimeout(1) == EventLoopResult::Unsupported);
		return;
	}
	EventLoopResult wake{}, poll{};
	std::thread worker([&] {
		poll = context.pollEvents();
		wake = context.wakeEventLoop();
	});
	worker.join();
	CHECK(poll == EventLoopResult::WrongThread);
	CHECK(wake == EventLoopResult::Succeeded);
	CHECK(context.waitEventsTimeout(0.1) == EventLoopResult::Succeeded);
	CHECK_FALSE(context.hasPendingEvents());
	CHECK(context.waitEventsTimeout(0.01) == EventLoopResult::TimedOut);
	std::thread later([&] {
		(void)context.wakeEventLoop();
	});
	CHECK(context.waitEventsTimeout(1) == EventLoopResult::Succeeded);
	later.join();
}

TEST_CASE("A reserved queue slot preserves a release after ordinary overflow",
          "[platform][event-loop]") {
	EventQueue queue{3, 1, [](const Event& event) noexcept {
		                 return event.is<KeyReleased>();
	                 }};
	CHECK(queue.publish({TextInput{"owned UTF-8"}}) == Publication::Published);
	CHECK(queue.publish({KeyPressed{}}) == Publication::Published);
	CHECK(queue.publish({KeyPressed{}}) == Publication::Full);
	CHECK(queue.publish({KeyReleased{}}) == Publication::Published);
	CHECK(queue.publish({KeyReleased{}}) == Publication::Full);
	CHECK(queue.stats().rejected == 2);
	auto event = queue.pop();
	REQUIRE(event);
	CHECK(event->get<TextInput>()->text == "owned UTF-8");
	CHECK(queue.take().back().is<KeyReleased>());
}

TEST_CASE("Scope classifies events without a native window", "[platform][event-loop]") {
	const Event application{ApplicationQuitRequested{}};
	CHECK(scope(application) == EventScope::Application);
	CHECK(!application.metadata.window);
	CHECK(
	    (EventFilter{.scope = EventScope::Application, .type = EventType::ApplicationQuitRequested}
		     .matches(application)));
	CHECK(scope(Event{DisplayConnected{DisplayId{7}}}) == EventScope::Platform);
	CHECK(scope(Event{GamepadConnected{}, {.device = DeviceId{8}}}) == EventScope::Device);
}

TEST_CASE("Context reports overflow while retaining destruction events", "[platform][event-loop]") {
	Context context;
	Window window{context};
	for (int i = 0; i < 13000; ++i) {
		REQUIRE(window.open({.backend = WindowBackend::Headless}));
		window.close();
	}
	const auto stats = context.eventQueueStatistics();
	CHECK(stats.pending == stats.peakPending);
	CHECK(stats.dropped > 0);
	CHECK(stats.collected + stats.dropped == 65000);
	CHECK(context.pollEvents() == EventLoopResult::Overflow);

	Event event;
	int windowDestructions{}, surfaceDestructions{};
	while (context.nextEvent(event)) {
		windowDestructions += event.is<WindowDestroyed>();
		surfaceDestructions += event.is<SurfaceDestroyed>();
	}
	CHECK(windowDestructions == 13000);
	CHECK(surfaceDestructions == 13000);
	CHECK(context.pollEvents() == EventLoopResult::Succeeded);
}

TEST_CASE("Context never reuses a managed window identity after reinitialization",
          "[platform][event-loop]") {
	WindowId original;
	{
		Context context;
		Window window{context};
		REQUIRE(window.open({.backend = WindowBackend::Headless}));
		original = window.id();
	}
	Context context;
	Window window{context};
	REQUIRE(window.open({.backend = WindowBackend::Headless}));
	CHECK(window.id() != original);
	CHECK(context.supportsEvent(EventType::WindowCreated));
	CHECK_FALSE(context.supportsEvent(EventType::ClipboardChanged));
}
