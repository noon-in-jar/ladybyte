#include <catch2/catch_test_macros.hpp>
#include <detail/surface.h>

#include <algorithm>
#include <array>
#include <thread>
#include <type_traits>
#include <unordered_set>

using namespace ladybyte::platform;

TEST_CASE("Platform identity values are structurally typed",
		  "[platform][identity]") {
	static_assert(std::is_trivially_copyable_v<WindowId>);
	static_assert(!std::is_convertible_v<WindowId, DisplayId>);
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
	std::vector<std::jthread>				workers;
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
	REQUIRE(mock.emitTouch<TouchStarted>(12, {}, 2));
	REQUIRE(mock.emitTouch<TouchEnded>(12, {}, 2));
	REQUIRE(mock.emit(SurfaceDestroyed{}));
	REQUIRE(mock.emit(SurfaceCreated{}));
	CHECK_FALSE(mock.emitTouch<TouchMoved>(12, {}, 2));
	REQUIRE(mock.emitTouch<TouchStarted>(12, {}, 2));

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

TEST_CASE(
	"Reconnecting a display with a reused native key retires its old identity",
	"[platform][identity]") {
	Context			 context;
	detail::Headless mock;
	mock.owner = &context;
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
