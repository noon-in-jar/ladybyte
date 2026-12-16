#include "../../test_thread.h"

#include <algorithm>
#include <array>
#include <type_traits>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <detail/event_runtime.h>
#include <detail/linux/wayland/outputs.h>
#include <detail/surface.h>

using namespace ladybyte::platform;

TEST_CASE("Linux display enumeration prefers Wayland when both sessions exist",
          "[platform][display]") {
	using detail::LinuxDisplaySource;
	CHECK(detail::preferredDisplaySource(true, true) == LinuxDisplaySource::Wayland);
	CHECK(detail::preferredDisplaySource(true, false) == LinuxDisplaySource::Wayland);
	CHECK(detail::preferredDisplaySource(false, true) == LinuxDisplaySource::X11);
	CHECK(detail::preferredDisplaySource(false, false) == LinuxDisplaySource::None);
}

TEST_CASE("Platform identity values are structurally typed", "[platform][identity]") {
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

TEST_CASE("Platform identity allocation is concurrent and saturating", "[platform][identity]") {
	const auto first = detail::allocateIdentity<TouchId>();
	const auto next = detail::allocateIdentity<TouchId>();
	CHECK(first.valid());
	CHECK(first < next);

	std::array<std::array<TouchId, 512>, 4> allocations{};
	std::vector<TestThread> workers;
	for (auto& batch : allocations) {
		workers.emplace_back([&batch] {
			for (auto& id : batch) {
				id = detail::allocateIdentity<TouchId>();
			}
		});
	}
	workers.clear();
	std::unordered_set<TouchId> unique;
	for (const auto& batch : allocations) {
		CHECK(std::ranges::is_sorted(batch));
		for (auto id : batch) {
			CHECK(id > next);
			REQUIRE(unique.insert(id).second);
		}
	}

	constexpr auto maximum = std::numeric_limits<TouchId::ValueType>::max();
	detail::IdentityCounter exhausted(maximum - 1);
	std::array<TouchId::ValueType, 4> results{};
	for (auto& result : results) {
		workers.emplace_back([&] {
			result = exhausted.tryAllocate();
		});
	}
	workers.clear();
	CHECK(std::ranges::count(results, maximum) == 1);
	CHECK(std::ranges::count(results, 0) == 3);
	CHECK(exhausted.tryAllocate() == 0);
}

TEST_CASE("Window and surface events keep retired identities", "[platform][identity]") {
	Context context;
	Window first{context}, second{context};
	const WindowConfig config{.backend = WindowBackend::Headless};
	REQUIRE(first.open(config));
	REQUIRE(second.open(config));
	const auto original = first.id();
	const auto other = second.id();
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
	EventQueue queue;
	detail::Headless mock;
	mock.sink = &queue;
	mock.id = detail::allocateIdentity<WindowId>();
	REQUIRE(mock.emit(SurfaceCreated{}));
	REQUIRE(mock.emitTouch<TouchStarted>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(mock.emitTouch<TouchEnded>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(mock.emit(SurfaceDestroyed{}));
	REQUIRE(mock.emit(SurfaceCreated{}));
	CHECK_FALSE(mock.emitTouch<TouchMoved>(12, {}, ladybyte::platform::DeviceId{2}));
	REQUIRE(mock.emitTouch<TouchStarted>(12, {}, ladybyte::platform::DeviceId{2}));

	const auto events = queue.take();
	REQUIRE(events.size() == 6);
	CHECK(events[0].metadata.window == events[4].metadata.window);
	CHECK(events[0].metadata.surface == events[3].metadata.surface);
	CHECK(events[0].metadata.surface != events[4].metadata.surface);
	REQUIRE(events[1].is<TouchStarted>());
	REQUIRE(events[2].is<TouchEnded>());
	REQUIRE(events[5].is<TouchStarted>());
	CHECK(events[1].get<TouchStarted>()->contact == events[2].get<TouchEnded>()->contact);
	CHECK(events[1].get<TouchStarted>()->contact != events[5].get<TouchStarted>()->contact);
}

TEST_CASE("Stale and duplicate presentation notifications preserve the current "
          "surface",
          "[platform][identity]") {
	EventQueue queue;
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
	for (const auto& event : events) {
		state.apply(event);
	}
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
	EventQueue queue;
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
	const auto first = events[0].get<TouchStarted>()->contact;
	const auto second = events[1].get<TouchStarted>()->contact;
	CHECK(first != second);
	CHECK_FALSE(events[0].metadata.device);
	CHECK(events[2].get<TouchMoved>()->contact == first);
	CHECK(events[3].get<TouchCancelled>()->contact == first);
	CHECK(events[3].get<TouchCancelled>()->position.x == 8);
	CHECK(events[4].get<TouchCancelled>()->contact == second);
}

TEST_CASE("Reconnecting a display with a reused native key retires its old identity",
          "[platform][identity]") {
	Context context;
	detail::Headless mock;
	mock.owner = &context;
	Event queued;
	while (context.nextEvent(queued)) {
	}
	const std::array<ladybyte::core::u64, 1> keys{7};
	const auto original = mock.syncDisplays(keys, keys.front());
	REQUIRE(original.valid());
	const auto* display = context.findDisplay(original);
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
	std::unordered_set<DisplayId> unique(snapshot.displays.begin(), snapshot.displays.end());
	CHECK(unique.size() == snapshot.displays.size());
	for (const auto id : snapshot.displays) {
		CHECK(context.hasDisplay(id));
	}
	const auto repeated = context.enumerateDisplays();
	REQUIRE(repeated.status == DisplayEnumerationStatus::Succeeded);
	CHECK(repeated.displays == snapshot.displays);
}

TEST_CASE("Display enumeration from a lifecycle subscriber uses the current snapshot",
          "[platform][display][events]") {
	struct Capture {
		Context* context{};
		bool called{};
		DisplayId eventDisplay{};
		DisplayEnumeration snapshot;
		DisplayEnumerationStatus status{DisplayEnumerationStatus::Failed};
	};

	const auto callback = [](const Event& event, void* data) {
		if (!event.is<DisplayConnected>()) {
			return;
		}
		auto& capture = *static_cast<Capture*>(data);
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
	if (context.supports(PlatformCapability::MonitorEnumeration)) {
		CHECK(capture.status == DisplayEnumerationStatus::Succeeded);
	} else {
		CHECK((capture.status == DisplayEnumerationStatus::Unsupported ||
		       capture.status == DisplayEnumerationStatus::Failed));
	}
#ifdef LADYBYTE_TEST_HEADLESS
	CHECK(capture.snapshot.displays == std::vector<DisplayId>{connected});
#endif
	if (capture.status == DisplayEnumerationStatus::Succeeded) {
		for (const auto id : capture.snapshot.displays) {
			CHECK(context.hasDisplay(id));
		}
	}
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
	while (context.nextEvent(queued)) {
		if (const auto* event = queued.get<DisplayConnected>()) {
			connected.push_back(event->display);
		}
	}
	REQUIRE(connected.size() == 3);
	const std::unordered_set<DisplayId> unique(connected.begin(), connected.end());
	CHECK(unique.size() == connected.size());
	for (const auto id : connected) {
		CHECK(context.hasDisplay(id));
	}
	const std::array<ladybyte::core::u64, 3> reordered{33, 11, 22};
	CHECK(mock.syncDisplays(reordered, 22) == current);
	CHECK_FALSE(context.nextEvent(queued));
}

struct detail::LinuxConnection::Fixture {
	static auto& runtime(Context& context) {
		return *context.events_;
	}

	static auto& slot(Context& context, WindowBackend backend) {
		return backend == WindowBackend::Wayland ? context.wayland : context.x11;
	}

	static bool refresh(Context& context) {
		return refreshSources(context);
	}

	static bool reconcile(Context& context) {
		return context.refreshDisplayAuthority();
	}

	static void disableEnumeration(Context& context) {
		context.capabilitySnapshot = {};
	}

	static void signal(Context& context) {
		context.publishGlobal(DisplayConfigurationChanged{});
	}
};

TEST_CASE("Subscribers read the committed snapshot without a nested poll", "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	const auto before = context.enumerateDisplays();
	Event queued;
	while (context.nextEvent(queued)) {
	}

	struct Capture {
		Context& context;
		DisplayEnumeration snapshot;
		EventLoopResult poll{};
		int calls{};
	} capture{context};

	auto subscription = context.subscribeEvents(
	    {},
	    [](const Event&, void* data) {
		    auto& c = *static_cast<Capture*>(data);
		    ++c.calls;
		    c.snapshot = c.context.enumerateDisplays();
		    c.poll = c.context.pollEvents();
	    },
	    &capture);
	REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
	        EventLoopResult::Succeeded);
	detail::LinuxConnection::Fixture::signal(context);
	REQUIRE(context.dispatchEvents() == 1);
	CHECK(capture.calls == 1);
	CHECK(capture.poll == EventLoopResult::Failed);
	CHECK(capture.snapshot.status == before.status);
	if (before.status == DisplayEnumerationStatus::Unsupported) {
		CHECK(capture.snapshot.displays.empty());
	}
	CHECK(capture.snapshot.displays == before.displays);
#ifdef LADYBYTE_TEST_HEADLESS
	CHECK(capture.snapshot.status == DisplayEnumerationStatus::Succeeded);
	CHECK(capture.snapshot.displays.empty());
#endif
}

#ifdef LADYBYTE_TEST_HEADLESS
namespace {
	using Fixture = detail::LinuxConnection::Fixture;

	struct Source final : detail::LinuxConnection {
		struct Output {
			DisplayId id;
		};

		std::map<uint32_t, std::unique_ptr<Output>> outputs;
		detail::WaylandOutputs<> state;
		WindowBackend backend;
		bool live = true, failed{};
		bool primarySupported{};
		ladybyte::core::u64 primaryKey{};

		bool primaryDisplayAvailable() const noexcept override {
			return primarySupported;
		}

		ladybyte::core::u64 primaryDisplayKey() const noexcept override {
			return primaryKey;
		}

		int commits{}, callbacks{};
		bool* destroyed{};

		explicit Source(WindowBackend b)
		    : backend(b) {}

		~Source() override {
			if (destroyed) {
				*destroyed = true;
			}
		}

		void describe_capabilities(detail::CapabilityRegistry&) const noexcept override {}

		WindowBackend displayBackend() const noexcept override {
			return backend;
		}

		int descriptor() const override {
			return -1;
		}

		short prepare(Nanoseconds&) override {
			return 0;
		}

		bool finish(short) override {
			return false;
		}

		bool dispatch() override {
			return false;
		}

		bool connectionHealthy() const noexcept override {
			return live;
		}

		bool displayEnumerationAvailable() const noexcept override {
			return live;
		}

		bool displayHotplugAvailable() const noexcept override {
			return live;
		}

		bool displaySnapshotAvailable() const noexcept override {
			return live && state.valid;
		}

		void add(uint32_t name) {
			state.bind(name, 1, [&] {
				if (failed) {
					return false;
				}
				outputs.emplace(name, std::make_unique<Output>());
				return true;
			});
		}

		bool refreshDisplaySnapshot() noexcept override {
			return state.synchronize(
			    outputs,
			    [this](auto key, auto) {
				    add(key);
			    },
			    [this](const auto& keys) {
				    ++commits;
				    return !failed && syncDisplays(backend, keys);
			    });
		}

		void observed() override {
			refreshDisplaySnapshot();
		}

		void displayIdentitiesChanged(
		    const std::map<ladybyte::core::u64, DisplayId>& ids) noexcept override {
			++callbacks;
			state.assign(outputs, ids);
		}

		void configure(uint32_t name) {
			publish(DisplayConfigurationChanged{outputs.at(name)->id});
		}

		DisplayId id(uint32_t name) const {
			return outputs.at(name)->id;
		}
	};

	Source& install(Context& context,
	                WindowBackend backend,
	                std::initializer_list<uint32_t> keys,
	                bool failed = false) {
		auto source = std::make_unique<Source>(backend);
		auto& ref = *source;
		ref.failed = failed;
		for (auto key : keys) {
			ref.add(key);
		}
		Fixture::slot(context, backend) = std::move(source);
		ref.observe(context);
		return ref;
	}
}  // namespace

TEST_CASE("Subscriber status distinguishes missing capabilities from a failed "
          "snapshot",
          "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	auto expected = DisplayEnumerationStatus::Failed;
	SECTION("unsupported with an initialized registry") {
		Fixture::disableEnumeration(context);
		expected = DisplayEnumerationStatus::Unsupported;
	}
	SECTION("supported but no successful collection") {
		Fixture::runtime(context).displaySnapshotInitialized = false;
	}

	struct Capture {
		Context& context;
		DisplayEnumeration snapshot;
		int calls{};
	} c{context};

	auto subscription = context.subscribeEvents(
	    {},
	    [](const Event&, void* data) {
		    auto& capture = *static_cast<Capture*>(data);
		    ++capture.calls;
		    capture.snapshot = capture.context.enumerateDisplays();
	    },
	    &c);
	REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
	        EventLoopResult::Succeeded);
	Fixture::signal(context);
	REQUIRE(context.dispatchEvents() == 1);
	REQUIRE(c.calls == 1);
	CHECK(c.snapshot.status == expected);
	CHECK(c.snapshot.displays.empty());
}

TEST_CASE("Wayland observation precedes authority and hotplug updates the "
          "committed mapping",
          "[platform][display]") {
	bool destroyed{};
	{
		Context context;
		auto& wl = install(context, WindowBackend::Wayland, {});
		wl.destroyed = &destroyed;
		REQUIRE(wl.state.valid);
		REQUIRE(Fixture::reconcile(context));
		CHECK(Fixture::runtime(context).displayAuthority == WindowBackend::Wayland);
		CHECK(context.enumerateDisplays().displays.empty());
		wl.add(11);
		REQUIRE(Fixture::refresh(context));
		CHECK(wl.commits == 2);
		const auto first = wl.id(11);
		REQUIRE(first);
		const auto saved = context.enumerateDisplays();
		REQUIRE(saved.displays == std::vector<DisplayId>{first});
		Event event;
		REQUIRE(context.nextEvent(event));
		REQUIRE(event.is<DisplayConnected>());
		CHECK(event.get<DisplayConnected>()->display == first);
		wl.add(22);
		REQUIRE(Fixture::refresh(context));
		const auto second = wl.id(22);
		REQUIRE(second);
		CHECK(second != first);
		CHECK(wl.id(11) == first);
		CHECK(context.findDisplay(second));
		wl.configure(22);
		REQUIRE(context.nextEvent(event));
		REQUIRE(event.is<DisplayConnected>());
		CHECK(event.get<DisplayConnected>()->display == second);
		REQUIRE(context.nextEvent(event));
		REQUIRE(event.is<DisplayConfigurationChanged>());
		CHECK(event.get<DisplayConfigurationChanged>()->display == second);
		wl.outputs.erase(11);
		wl.failed = true;
		CHECK_FALSE(Fixture::refresh(context));
		CHECK(context.hasDisplay(first));
		CHECK_FALSE(context.nextEvent(event));
		wl.failed = false;
		REQUIRE(Fixture::refresh(context));
		CHECK_FALSE(context.hasDisplay(first));
		CHECK(saved.displays == std::vector<DisplayId>{first});

		struct Capture {
			Context& context;
			DisplayEnumeration snapshot;
		} capture{context};

		auto subscription = context.subscribeEvents(
		    {},
		    [](const Event& e, void* data) {
			    auto& c = *static_cast<Capture*>(data);
			    if (e.is<DisplayDisconnected>()) {
				    c.snapshot = c.context.enumerateDisplays();
			    }
		    },
		    &capture);
		REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
		        EventLoopResult::Succeeded);
		REQUIRE(context.dispatchEvents() == 1);
		CHECK(capture.snapshot.status == DisplayEnumerationStatus::Succeeded);
		CHECK(capture.snapshot.displays == std::vector<DisplayId>{second});
		CHECK_FALSE(destroyed);
	}
	CHECK(destroyed);
}

TEST_CASE("Failed Wayland observation recovers and authority transitions roll back",
          "[platform][display]") {
	Context context;
	auto& wl = install(context, WindowBackend::Wayland, {10, 20}, true);
	REQUIRE_FALSE(Fixture::refresh(context));
	CHECK_FALSE(wl.state.valid);
	CHECK(wl.state.unresolved.size() == 2);
	auto& x = install(context, WindowBackend::X11, {30});
	REQUIRE(Fixture::reconcile(context));
	const auto original = x.id(30);
	REQUIRE(original);
	Event event;
	REQUIRE(context.nextEvent(event));
	auto& runtime = Fixture::runtime(context);
	const auto allocate = runtime.allocateDisplay;
	runtime.allocateDisplay = []() noexcept {
		return DisplayId{};
	};
	wl.failed = false;
	CHECK_FALSE(Fixture::refresh(context));
	CHECK(wl.state.valid);
	CHECK(wl.state.unresolved.empty());
	CHECK_FALSE(wl.id(10));
	CHECK(context.hasDisplay(original));
	CHECK_FALSE(context.nextEvent(event));
	runtime.allocateDisplay = allocate;
	REQUIRE(Fixture::refresh(context));
	REQUIRE_FALSE(context.hasDisplay(original));
	REQUIRE_FALSE(x.id(30));
	const auto a = wl.id(10), b = wl.id(20);
	REQUIRE(a);
	REQUIRE(b);
	CHECK(a != b);
	CHECK(context.hasDisplay(a));
	CHECK(context.hasDisplay(b));
	for (int i = 0; i < 3; ++i) {
		REQUIRE(context.nextEvent(event));
		CHECK((i == 0 ? event.is<DisplayDisconnected>() : event.is<DisplayConnected>()));
	}
	x.add(40);
	x.configure(40);
	REQUIRE(Fixture::refresh(context));
	CHECK_FALSE(x.id(40));
	CHECK_FALSE(context.nextEvent(event));
	SECTION("inactive loss preserves authority") {
		x.live = false;
		REQUIRE(Fixture::refresh(context));
		CHECK(wl.id(10) == a);
		CHECK_FALSE(context.nextEvent(event));
	}
	SECTION("fallback replaces retired identities") {
		wl.live = false;
		REQUIRE(Fixture::refresh(context));
		CHECK_FALSE(context.hasDisplay(a));
		CHECK_FALSE(context.hasDisplay(b));
		CHECK_FALSE(wl.id(10));
		CHECK(x.id(30) != original);
		CHECK(context.hasDisplay(x.id(30)));
		CHECK(context.hasDisplay(x.id(40)));
	}
	SECTION("failed hotplug preserves both displays") {
		wl.outputs.erase(10);
		wl.add(50);
		runtime.allocateDisplay = []() noexcept {
			return DisplayId{};
		};
		CHECK_FALSE(Fixture::refresh(context));
		CHECK(context.hasDisplay(a));
		CHECK(context.hasDisplay(b));
		CHECK_FALSE(context.nextEvent(event));
	}
}
#endif

TEST_CASE("An unrecordable Wayland global blocks partial snapshots until "
          "reinitialization",
          "[platform][display]") {
	struct FailedRecords : std::map<uint32_t, uint32_t> {
		void insert_or_assign(uint32_t, uint32_t) {
			throw std::bad_alloc{};
		}
	};

	detail::WaylandOutputs<FailedRecords> state;
	std::map<uint32_t, int> outputs{{1, 0}};
	int commits{};
	auto synchronize = [&] {
		return state.synchronize(
		    outputs,
		    [](auto, auto) {},
		    [&](const auto&) {
			    ++commits;
			    return true;
		    });
	};
	REQUIRE(synchronize());
	bool inside{}, disconnected{}, premature{};
	const bool dispatched = state.dispatch(
	    [&] {
		    inside = true;
		    state.bind(2, 1, [] {
			    return false;
		    });
		    inside = false;
		    return 0;
	    },
	    [&] {
		    premature = inside;
		    disconnected = true;
	    });
	CHECK_FALSE(dispatched);
	CHECK(disconnected);
	CHECK_FALSE(premature);
	REQUIRE(state.incomplete);
	CHECK(state.valid);
	CHECK_FALSE(synchronize());
	outputs.clear();
	CHECK_FALSE(synchronize());
	CHECK(commits == 1);
}

#ifdef LADYBYTE_TEST_HEADLESS
TEST_CASE("Wayland starts with private native keys and exposes exactly the "
          "initial set",
          "[platform][display]") {
	Context context;
	auto& wl = install(context, WindowBackend::Wayland, {1});
	SECTION("one") {}
	SECTION("multiple") {
		wl.add(2);
		wl.add(3);
		REQUIRE(wl.refreshDisplaySnapshot());
	}
	REQUIRE(wl.state.valid);
	for (const auto& entry : wl.outputs) {
		CHECK_FALSE(entry.second->id);
	}
	REQUIRE(Fixture::reconcile(context));
	const auto snapshot = context.enumerateDisplays();
	REQUIRE(snapshot.status == DisplayEnumerationStatus::Succeeded);
	REQUIRE(snapshot.displays.size() == wl.outputs.size());
	for (const auto& entry : wl.outputs) {
		const auto id = entry.second->id;
		REQUIRE(id);
		CHECK(context.hasDisplay(id));
		CHECK(context.findDisplay(id));
		CHECK(std::ranges::count(snapshot.displays, id) == 1);
	}
}
#endif

TEST_CASE("Primary display queries resolve existing identities or report absence",
          "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	const auto result = context.primaryDisplay();
	if (context.supports(PlatformCapability::PrimaryDisplay)) {
		REQUIRE(result.status == DisplayEnumerationStatus::Succeeded);
		if (result.display) {
			CHECK(context.hasDisplay(result.display));
			CHECK(context.findDisplay(result.display));
		}
	} else {
		CHECK(result.status == DisplayEnumerationStatus::Unsupported);
	}
#ifdef LADYBYTE_TEST_HEADLESS
	CHECK_FALSE(result.display);
#endif
}
#ifdef LADYBYTE_TEST_HEADLESS
TEST_CASE("Primary selection changes independently of display identities", "[platform][display]") {
	Context context;
	auto& source = install(context, WindowBackend::X11, {11, 22});
	source.primarySupported = true;
	source.primaryKey = 11;
	REQUIRE(Fixture::reconcile(context));
	const auto first = source.id(11), second = source.id(22);
	REQUIRE(first);
	REQUIRE(second);
	CHECK(context.primaryDisplay().display == first);
	source.primaryKey = 22;
	CHECK(context.primaryDisplay().display == second);
	CHECK(source.id(11) == first);
	CHECK(source.id(22) == second);
	Event event;
	while (context.nextEvent(event)) {
	}

	struct Capture {
		Context& context;
		PrimaryDisplay primary;
	} c{context};

	auto subscription = context.subscribeEvents(
	    {},
	    [](const Event&, void* data) {
		    auto& capture = *static_cast<Capture*>(data);
		    capture.primary = capture.context.primaryDisplay();
	    },
	    &c);
	REQUIRE(context.setEventDispatchMode(EventDispatchMode::Callback) ==
	        EventLoopResult::Succeeded);
	Fixture::signal(context);
	REQUIRE(context.dispatchEvents() == 1);
	CHECK(c.primary.status == DisplayEnumerationStatus::Succeeded);
	CHECK(c.primary.display == second);
	source.primaryKey = 0;
	CHECK(context.primaryDisplay().status == DisplayEnumerationStatus::Succeeded);
	CHECK_FALSE(context.primaryDisplay().display);
	source.primarySupported = false;
	CHECK(context.primaryDisplay().status == DisplayEnumerationStatus::Unsupported);
	source.outputs.clear();
	REQUIRE(Fixture::refresh(context));
	source.primarySupported = true;
	CHECK_FALSE(context.primaryDisplay().display);
}
#endif

TEST_CASE("Primary queries enforce Context ownership and initialization", "[platform][display]") {
	Context context;
	REQUIRE(context.is_initialized());
	PrimaryDisplay result;
	TestThread worker([&] {
		result = context.primaryDisplay();
	});
	worker.join();
	CHECK(result.status == DisplayEnumerationStatus::WrongThread);
	CHECK_FALSE(result.display);
	Context unavailable;
	REQUIRE_FALSE(unavailable.is_initialized());
	CHECK(unavailable.primaryDisplay().status == DisplayEnumerationStatus::NotInitialized);
}
#ifdef LADYBYTE_TEST_HEADLESS
TEST_CASE("Primary queries reject unsupported semantics before collection", "[platform][display]") {
	Context context;
	auto& wl = install(context, WindowBackend::Wayland, {11});
	REQUIRE(Fixture::reconcile(context));
	wl.failed = true;
	Fixture::runtime(context).displaySnapshotInitialized = false;
	const int commits = wl.commits;
	CHECK(context.primaryDisplay().status == DisplayEnumerationStatus::Unsupported);
	CHECK(wl.commits == commits);
	Fixture::runtime(context).dispatching = true;
	CHECK(context.primaryDisplay().status == DisplayEnumerationStatus::Unsupported);
	Fixture::runtime(context).dispatching = false;
}

TEST_CASE("Primary removal and failed refresh retain a coherent committed selection",
          "[platform][display]") {
	Context context;
	auto& x = install(context, WindowBackend::X11, {11, 22});
	x.primarySupported = true;
	x.primaryKey = 11;
	REQUIRE(Fixture::reconcile(context));
	const auto first = x.id(11), second = x.id(22);
	x.outputs.erase(11);
	x.failed = true;
	CHECK_FALSE(Fixture::refresh(context));
	Fixture::runtime(context).dispatching = true;
	const auto retained = context.primaryDisplay();
	Fixture::runtime(context).dispatching = false;
	CHECK(retained.status == DisplayEnumerationStatus::Succeeded);
	CHECK(retained.display == first);
	CHECK(context.hasDisplay(first));
	x.failed = false;
	REQUIRE(Fixture::refresh(context));
	x.primaryKey = 22;
	CHECK(context.primaryDisplay().display == second);
	CHECK_FALSE(context.hasDisplay(first));
	x.outputs.clear();
	REQUIRE(Fixture::refresh(context));
	x.primaryKey = 0;
	CHECK_FALSE(context.primaryDisplay().display);
	x.add(33);
	REQUIRE(Fixture::refresh(context));
	x.primaryKey = 33;
	CHECK(context.primaryDisplay().display == x.id(33));
	CHECK(x.id(33) != first);
}

TEST_CASE("Primary capabilities follow X11 Wayland authority transitions", "[platform][display]") {
	Context context;
	auto& x = install(context, WindowBackend::X11, {11});
	x.primarySupported = true;
	x.primaryKey = 11;
	REQUIRE(Fixture::reconcile(context));
	REQUIRE(context.supports(PlatformCapability::PrimaryDisplay));
	const auto original = context.primaryDisplay().display;
	auto& wl = install(context, WindowBackend::Wayland, {22});
	REQUIRE(Fixture::reconcile(context));
	CHECK_FALSE(context.supports(PlatformCapability::PrimaryDisplay));
	CHECK(context.primaryDisplay().status == DisplayEnumerationStatus::Unsupported);
	wl.live = false;
	REQUIRE(Fixture::reconcile(context));
	CHECK(context.supports(PlatformCapability::PrimaryDisplay));
	const auto restored = context.primaryDisplay();
	CHECK(restored.status == DisplayEnumerationStatus::Succeeded);
	CHECK(restored.display == x.id(11));
	CHECK(restored.display != original);
}
#endif
