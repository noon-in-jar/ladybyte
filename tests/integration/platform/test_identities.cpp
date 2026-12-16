#include <catch2/catch_test_macros.hpp>
#include <detail/surface.h>
#include <detail/linux/connection.h>

#include "../../test_thread.h"
#include <algorithm>
#include <array>
#include <type_traits>
#include <unordered_set>
#include <vector>

using namespace ladybyte::platform;

TEST_CASE("Linux display enumeration prefers Wayland when both sessions exist",
		  "[platform][display]") {
	using detail::LinuxDisplaySource;
	CHECK(detail::preferredDisplaySource(true, true) ==
		  LinuxDisplaySource::Wayland);
	CHECK(detail::preferredDisplaySource(true, false) ==
		  LinuxDisplaySource::Wayland);
	CHECK(detail::preferredDisplaySource(false, true) == LinuxDisplaySource::X11);
	CHECK(detail::preferredDisplaySource(false, false) ==
		  LinuxDisplaySource::None);
}

TEST_CASE("Platform identity values are structurally typed",
		  "[platform][identity]") {
	static_assert(std::is_trivially_copyable_v<WindowId>);
	static_assert(!std::is_convertible_v<WindowId, DisplayId>);
	static_assert(!std::is_convertible_v<DeviceId, DeviceId::ValueType>);
	static_assert(!std::is_convertible_v<DeviceId::ValueType, DeviceId>);
	static_assert(!std::is_convertible_v<WindowId, WindowId::ValueType>);
	static_assert(!std::is_convertible_v<WindowId::ValueType, WindowId>);
	static_assert(!WindowId{}.valid());
	static_assert(!WindowId{0}.valid());
	static_assert(WindowId{1}.valid());
	static_assert(WindowId{1} < WindowId{2});
	std::unordered_set<WindowId> ids{WindowId{1}, WindowId{2}, WindowId{1}};
	CHECK(ids.size() == 2);
}

TEST_CASE("Platform identity allocation is concurrent and saturating",
		  "[platform][identity]") {
	const auto first = detail::allocateIdentity<TouchId>();
	const auto next	 = detail::allocateIdentity<TouchId>();
	CHECK(first.valid());
	CHECK(first < next);

	std::array<std::array<TouchId, 512>, 4> allocations{};
	std::vector<TestThread>					workers;
	for (auto &batch: allocations)
		workers.emplace_back([&batch] {
			for (auto &id: batch)
				id = detail::allocateIdentity<TouchId>();
		});
	workers.clear();
	std::unordered_set<TouchId> unique;
	for (const auto &batch: allocations) {
		CHECK(std::ranges::is_sorted(batch));
		for (auto id: batch) {
			CHECK(id > next);
			REQUIRE(unique.insert(id).second);
		}
	}

	constexpr auto maximum = std::numeric_limits<TouchId::ValueType>::max();
	detail::IdentityCounter			  exhausted(maximum - 1);
	std::array<TouchId::ValueType, 4> results{};
	for (auto &result: results)
		workers.emplace_back([&] { result = exhausted.tryAllocate(); });
	workers.clear();
	CHECK(std::ranges::count(results, maximum) == 1);
	CHECK(std::ranges::count(results, 0) == 3);
	CHECK(exhausted.tryAllocate() == 0);
}

TEST_CASE("Window and surface events keep retired identities",
		  "[platform][identity]") {
	Context			   context;
	Window			   first{context}, second{context};
	const WindowConfig config{.backend = WindowBackend::Headless};
	REQUIRE(first.open(config));
	REQUIRE(second.open(config));
	const auto original = first.id();
	const auto other	= second.id();
	CHECK(original != other);
	CHECK(context.findWindow(original) == &first);
	CHECK(std::as_const(context).findWindow(other) == &second);
	CHECK(context.findWindow({}) == nullptr);
	CHECK_FALSE(first.hasSurface());

	Event event;
	REQUIRE(context.nextEvent(event));
	REQUIRE(event.is<WindowCreated>());
	CHECK(event.metadata.window == original);
	REQUIRE(context.nextEvent(event));
	REQUIRE(event.is<FramebufferResized>());
	REQUIRE(context.nextEvent(event));
	REQUIRE(event.is<SurfaceCreated>());
	const auto surface = event.metadata.surface;
	REQUIRE(surface.valid());
	CHECK(first.surfaceId() == surface);
	CHECK(context.findSurfaceWindow(surface) == &first);

	first.close();
	CHECK_FALSE(context.hasWindow(original));
	CHECK_FALSE(context.hasSurface(surface));
	CHECK_FALSE(first.hasSurface());
	REQUIRE(first.open(config));
	CHECK(first.id() > original);
	CHECK(second.id() == other);
	bool destroyed = false;
	while (context.nextEvent(event)) {
		if (event.is<SurfaceDestroyed>()) {
			CHECK(event.metadata.window == original);
			CHECK(event.metadata.surface == surface);
			CHECK_FALSE(context.hasSurface(surface));
			destroyed = true;
		}
	}
	CHECK(destroyed);
	CHECK(first.hasSurface());
	CHECK(first.surfaceId() != surface);
}

TEST_CASE("Native contact and presentation reuse preserve queued identities",
		  "[platform][identity]") {
	EventQueue		 queue;
	detail::Headless mock;
	mock.sink = &queue;
	mock.id	  = detail::allocateIdentity<WindowId>();
	REQUIRE(mock.emit(SurfaceCreated{}));
	REQUIRE(
		mock.emitTouch<TouchStarted>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(
		mock.emitTouch<TouchEnded>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(mock.emit(SurfaceDestroyed{}));
	REQUIRE(mock.emit(SurfaceCreated{}));
	CHECK_FALSE(
		mock.emitTouch<TouchMoved>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(
		mock.emitTouch<TouchStarted>(12, {}, ladybyte::platform::DeviceId{2}));

	const auto events = queue.take();
	REQUIRE(events.size() == 6);
	CHECK(events[0].metadata.window == events[4].metadata.window);
	CHECK(events[0].metadata.surface == events[3].metadata.surface);
	CHECK(events[0].metadata.surface != events[4].metadata.surface);
	REQUIRE(events[1].is<TouchStarted>());
	REQUIRE(events[2].is<TouchEnded>());
	REQUIRE(events[5].is<TouchStarted>());
	CHECK(events[1].get<TouchStarted>()->contact ==
		  events[2].get<TouchEnded>()->contact);
	CHECK(events[1].get<TouchStarted>()->contact !=
		  events[5].get<TouchStarted>()->contact);
}

TEST_CASE("Stale and duplicate presentation notifications preserve the current "
		  "surface",
		  "[platform][identity]") {
	EventQueue		 queue;
	detail::Headless mock;
	mock.sink = &queue;
	WindowState state;
	REQUIRE(mock.emit(SurfaceCreated{}));
	CHECK_FALSE(mock.emit(SurfaceCreated{}));
	REQUIRE(mock.emit(SurfaceResized{640, 480}));
	REQUIRE(mock.emit(SurfaceDestroyed{}));
	CHECK_FALSE(mock.emit(SurfaceDestroyed{}));
	CHECK_FALSE(mock.emit(SurfaceResized{320, 240}));
	REQUIRE(mock.emit(SurfaceCreated{}));
	REQUIRE(mock.emit(SurfaceResized{800, 600}));

	const auto events = queue.take();
	REQUIRE(events.size() == 5);
	const auto original = events[0].get<SurfaceCreated>()->surface;
	REQUIRE(original);
	CHECK(events[1].get<SurfaceResized>()->surface == original);
	CHECK(events[2].get<SurfaceDestroyed>()->surface == original);
	CHECK_FALSE(state.surfaceIdentity);
	for (const auto &event: events)
		state.apply(event);
	const auto current = events[3].get<SurfaceCreated>()->surface;
	CHECK(current > original);
	CHECK(state.surfaceIdentity == current);
	CHECK(state.surfaceGeneration == 2);
	state.apply(events[3]);
	state.apply(events[0]);
	state.apply(events[1]);
	state.apply(events[2]);
	CHECK(state.surfaceIdentity == current);
	CHECK(state.surfaceGeneration == 2);
	CHECK(state.pixelWidth == 800);
}

TEST_CASE("Native contact scopes isolate simultaneous device-less contacts",
		  "[platform][identity]") {
	EventQueue		 queue;
	detail::Headless mock;
	mock.sink = &queue;
	REQUIRE(mock.emitTouch<TouchStarted>(0, {}, {}, 1));
	REQUIRE(mock.emitTouch<TouchStarted>(0, {}, {}, 2));
	CHECK_FALSE(mock.emitTouch<TouchStarted>(0, {}, {}, 1));
	REQUIRE(mock.emitTouch<TouchMoved>(0, {8, 9}, {}, 1));
	mock.cancelContacts();
	CHECK_FALSE(mock.emitTouch<TouchEnded>(0, {}, {}, 2));

	const auto events = queue.take();
	REQUIRE(events.size() == 5);
	const auto first  = events[0].get<TouchStarted>()->contact;
	const auto second = events[1].get<TouchStarted>()->contact;
	CHECK(first != second);
	CHECK_FALSE(events[0].metadata.device);
	CHECK(events[2].get<TouchMoved>()->contact == first);
	CHECK(events[3].get<TouchCancelled>()->contact == first);
	CHECK(events[3].get<TouchCancelled>()->position.x == 8);
	CHECK(events[4].get<TouchCancelled>()->contact == second);
}

TEST_CASE(
	"Reconnecting a display with a reused native key retires its old identity",
	"[platform][identity]") {
	Context			 context;
	detail::Headless mock;
	mock.owner = &context;
	Event queued;
	while (context.nextEvent(queued)) {
	}
	const std::array<ladybyte::core::u64, 1> keys{7};
	const auto original = mock.syncDisplays(keys, keys.front());
	REQUIRE(original.valid());
	const auto *display = context.findDisplay(original);
	REQUIRE(display);
	CHECK(display->id() == original);
	CHECK(mock.syncDisplays(keys, keys.front()) == original);
	mock.syncDisplays({}, keys.front());
	CHECK_FALSE(context.hasDisplay(original));
	const auto replacement = mock.syncDisplays(keys, keys.front());
	CHECK(replacement > original);
	CHECK(context.hasDisplay(replacement));

	Event event;
	REQUIRE(context.nextEvent(event));
	REQUIRE(event.is<DisplayConnected>());
	CHECK(event.get<DisplayConnected>()->display == original);
	REQUIRE(context.nextEvent(event));
	REQUIRE(event.is<DisplayDisconnected>());
	CHECK(event.get<DisplayDisconnected>()->display == original);
	CHECK_FALSE(context.hasDisplay(original));
}

TEST_CASE("Display enumeration returns a deduplicated live identity snapshot",
		  "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	const auto snapshot = context.enumerateDisplays();
	if (!context.supports(PlatformCapability::MonitorEnumeration)) {
		CHECK(snapshot.status == DisplayEnumerationStatus::Unsupported);
		CHECK(snapshot.displays.empty());
		return;
	}
	REQUIRE(snapshot.status == DisplayEnumerationStatus::Succeeded);
	std::unordered_set<DisplayId> unique(snapshot.displays.begin(),
										 snapshot.displays.end());
	CHECK(unique.size() == snapshot.displays.size());
	for (const auto id : snapshot.displays)
		CHECK(context.hasDisplay(id));
	const auto repeated = context.enumerateDisplays();
	REQUIRE(repeated.status == DisplayEnumerationStatus::Succeeded);
	CHECK(repeated.displays == snapshot.displays);
}

TEST_CASE("Display enumeration from a lifecycle subscriber uses the current snapshot",
		  "[platform][display][events]") {
	struct Capture {
		Context *context{};
		bool called{};
	DisplayId eventDisplay{};
	DisplayEnumeration snapshot;
		DisplayEnumerationStatus status{DisplayEnumerationStatus::Failed};
	};
	const auto callback = [](const Event &event, void *data) {
		if (!event.is<DisplayConnected>())
			return;
		auto &capture = *static_cast<Capture *>(data);
		capture.called = true;
		capture.eventDisplay = event.get<DisplayConnected>()->display;
		capture.snapshot = capture.context->enumerateDisplays();
		capture.status = capture.snapshot.status;
	};

	Context context;
	REQUIRE(context.is_initialized());
	Event queued;
	while (context.nextEvent(queued)) {
	}
	Capture capture{&context};
	auto subscription = context.subscribeEvents({}, callback, &capture);
	REQUIRE(subscription.valid());
	REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
			EventLoopResult::Succeeded);
	detail::Headless mock;
	mock.owner = &context;
	const std::array<ladybyte::core::u64, 1> key{91};
	const auto connected = mock.syncDisplays(key, key.front());
	REQUIRE(connected);
	REQUIRE(context.dispatchEvents() > 0);
	CHECK(capture.called);
	CHECK(capture.eventDisplay == connected);
	if (context.supports(PlatformCapability::MonitorEnumeration))
		CHECK(capture.status == DisplayEnumerationStatus::Succeeded);
	else
		CHECK((capture.status == DisplayEnumerationStatus::Unsupported ||
			   capture.status == DisplayEnumerationStatus::Failed));
	if (capture.status == DisplayEnumerationStatus::Succeeded)
		for (const auto id : capture.snapshot.displays)
			CHECK(context.hasDisplay(id));
}

TEST_CASE("Display topology synchronization deduplicates and preserves unchanged IDs",
		  "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	detail::Headless mock;
	mock.owner = &context;
	Event queued;
	while (context.nextEvent(queued)) {
	}
	const std::array<ladybyte::core::u64, 0> empty{};
	mock.syncDisplays(empty, 0);
	CHECK_FALSE(context.nextEvent(queued));
	const std::array<ladybyte::core::u64, 5> initial{11, 11, 22, 22, 33};
	const auto current = mock.syncDisplays(initial, 22);
	REQUIRE(current);
	CHECK(context.hasDisplay(current));
	std::vector<DisplayId> connected;
	while (context.nextEvent(queued))
		if (const auto *event = queued.get<DisplayConnected>())
			connected.push_back(event->display);
	REQUIRE(connected.size() == 3);
	const std::unordered_set<DisplayId> unique(connected.begin(), connected.end());
	CHECK(unique.size() == connected.size());
	for (const auto id : connected)
		CHECK(context.hasDisplay(id));
	const std::array<ladybyte::core::u64, 3> reordered{33, 11, 22};
	CHECK(mock.syncDisplays(reordered, 22) == current);
	CHECK_FALSE(context.nextEvent(queued));
}
