#include <catch2/catch_test_macros.hpp>
#include <ladybyte/app/events.h>
#include <ladybyte/core/memory/allocator.h>
#include <thread>
using namespace ladybyte::app;
using namespace std::chrono_literals;
TEST_CASE("Owned events and adjacent coalescing", "[events]") {
	EventQueue	queue(2, std::pmr::get_default_resource(), coalesceEvents);
	std::string text = "日本語";
	queue.publish({TextInput{text}});
	text.clear();
	queue.publish({MouseMoved{{1, 1}, {1, 1}}, {1}});
	CHECK(queue.publish({MouseMoved{{3, 1}, {2, 0}}, {1}}) ==
		  Publication::Merged);
	CHECK(queue.publish({MouseMoved{}, {2}}) == Publication::Full);
	auto batch = queue.take();
	REQUIRE(batch.size() == 2);
	CHECK(category(batch[0]) == Category::Text);
	CHECK(batch[0].get<TextInput>()->text == "日本語");
	CHECK(batch[1].metadata.sequence == 3);
	CHECK(batch[1].metadata.timestamp >= batch[0].metadata.timestamp);
	CHECK(batch[1].get<MouseMoved>()->delta.x == 3);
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
		{Stage::Filter, Category::Window, 2, 3});
	later	= d.subscribe([&](auto &) { FAIL(); });
	auto ui = d.subscribe(
		[&](auto &, DispatchContext &c) {
			CHECK(c.handled());
			c.stopPropagation();
			++calls;
		},
		{Stage::Ui});
	auto result = d.dispatch({WindowCloseRequested{}, {2, 3}}, true);
	REQUIRE(result);
	CHECK(result->prevented());
	CHECK(calls == 2);
}

TEST_CASE("Queue boundaries preserve semantics and release allocator storage",
		  "[events]") {
	ladybyte::core::memory::System storage;
	{
		EventQueue q(0, &storage, coalesceEvents);
		q.publish({TouchMoved{5}, {1, 2}});
		q.publish({TouchMoved{6}, {1, 2}});
		q.publish({TouchMoved{6}, {2, 2}});
		q.publish({TouchMoved{6}, {2, 3}});
		q.publish({MouseScrolled{{1, 2}}});
		q.publish({MouseScrolled{{1, 2}, ScrollUnit::Pixels}});
		q.publish({MouseScrolled{{1, 2}, ScrollUnit::Pixels}});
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
