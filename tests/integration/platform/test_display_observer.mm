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

TEST_CASE("Cocoa primary display retains its native name across refreshes",
          "[platform][display]") {
  @autoreleasepool {
    Context context;
    REQUIRE(context.is_initialized());
    const auto primary = context.primaryDisplay();
    REQUIRE(primary.status == DisplayEnumerationStatus::Succeeded);
    if (!CGMainDisplayID()) {
      CHECK_FALSE(primary.display);
      return;
    }
    const auto *display = context.findDisplay(primary.display);
    REQUIRE(display);
    CHECK(display->isConnected());
    REQUIRE(context.enumerateDisplays().status == DisplayEnumerationStatus::Succeeded);
    REQUIRE(context.findDisplay(primary.display) == display);
    if (@available(macOS 10.15, *)) {
      for (NSScreen *screen in NSScreen.screens) {
        if ([screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue] == CGMainDisplayID()) {
          const std::string expected = screen.localizedName.UTF8String ?: "";
          CHECK(display->name() == expected);
          CHECK(display->hasName() == !expected.empty());
          return;
        }
      }
      FAIL("Primary display missing from NSScreen.screens");
    }
  }
}
