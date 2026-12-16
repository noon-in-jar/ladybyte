#include <ladybyte/app/events.h>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::app;

TEST_CASE("Routing snapshot respects removal and cancellation", "[events]") {
	Dispatcher d;
	Subscription later;
	int calls = 0;
	auto a = d.subscribe<WindowCloseRequested>(
	    [&](auto&, DispatchContext& c) {
		    later.reset();
		    CHECK_FALSE(d.dispatch({KeyPressed{}}));
		    c.markHandled();
		    CHECK(c.preventDefault());
		    ++calls;
	    },
	    {Stage::Filter, Category::Window, WindowId{2}, ladybyte::platform::DeviceId{3}});
	later = d.subscribe([&](auto&) {
		FAIL();
	});
	auto ui = d.subscribe(
	    [&](auto&, DispatchContext& c) {
		    CHECK(c.handled());
		    c.stopPropagation();
		    ++calls;
	    },
	    {Stage::Ui});
	auto result =
	    d.dispatch({WindowCloseRequested{}, {WindowId{2}, ladybyte::platform::DeviceId{3}}}, true);
	REQUIRE(result);
	CHECK(result->prevented());
	CHECK(calls == 2);
}

TEST_CASE("Dispatcher handles additions, lifetime and shutdown", "[events]") {
	Dispatcher d;
	int calls = 0;
	Subscription added;
	{
		auto removed = d.subscribe([&](auto&) {
			FAIL();
		});
	}
	auto a = d.subscribe([&](auto&, DispatchContext& c) {
		CHECK_FALSE(c.preventDefault());
		if (!calls) {
			added = d.subscribe([&](auto&) {
				++calls;
				d.shutdown();
			});
		}
		++calls;
	});
	d.dispatch({KeyPressed{}}, true);
	CHECK(calls == 1);
	d.dispatch({KeyPressed{}});
	CHECK(calls == 3);
	CHECK_FALSE(d.dispatch({KeyPressed{}}));
}
