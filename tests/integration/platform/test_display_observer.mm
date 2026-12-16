#import <AppKit/AppKit.h>
#include <catch2/catch_test_macros.hpp>
#include <detail/surface.h>

using namespace ladybyte::platform;

TEST_CASE("Cocoa display observers contain exceptions and detach before destruction",
		  "[platform][display]") {
	@autoreleasepool {
		Context context;
		REQUIRE(context.is_initialized());
		EventQueue queue{32};
		bool available = true;
		CHECK_FALSE(detail::installDesktopEvents(queue, {}, available));
		CHECK_FALSE(available);
		int calls{};
		auto observer = detail::installDesktopEvents(queue, [&] {
			++calls;
			throw std::bad_alloc{};
		}, available);
		REQUIRE(observer);
		REQUIRE(available);
		auto notify = [] {
			[NSNotificationCenter.defaultCenter
				postNotificationName:NSApplicationDidChangeScreenParametersNotification
							  object:NSApp];
		};
		notify();
		CHECK(calls == 1);
		observer.reset();
		notify();
		CHECK(calls == 1);
	}
}
