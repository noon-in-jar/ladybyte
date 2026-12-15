#include "test_thread.h"
#import <AppKit/AppKit.h>
#include <ladybyte/app/application.h>
#include <string_view>

using namespace ladybyte::app;
using namespace std::chrono_literals;

bool testContextEvents(ladybyte::platform::Context &context) {
	namespace platform = ladybyte::platform;
	platform::Event event;
	while (context.nextEvent(event)) {
	}
	[NSNotificationCenter.defaultCenter
		postNotificationName:NSApplicationDidChangeScreenParametersNotification
					  object:NSApp];
	if (!context.supportsEvent(
			platform::EventType::DisplayConfigurationChanged) ||
		!context.nextEvent(event) ||
		!event.is<platform::DisplayConfigurationChanged>() ||
		event.metadata.window)
		return false;

	platform::Window first{context}, second{context};
	if (!first.open({.title = "Ladybyte Context test A"}) ||
		!second.open({.title = "Ladybyte Context test B"}))
		return false;
	if (first.state().width != 0 || second.state().width != 0)
		return false;
	bool firstCreated = false, secondCreated = false;
	while (context.nextEvent(event)) {
		if (const auto *created = event.get<platform::WindowCreated>()) {
			if (event.metadata.window == first.id())
				firstCreated = first.state().width == created->width;
			if (event.metadata.window == second.id())
				secondCreated = second.state().width == created->width;
		}
	}
	if (!firstCreated || !secondCreated)
		return false;

	for (NSWindow *candidate in NSApp.windows) {
		if ([candidate.title isEqual:@"Ladybyte Context test B"]) {
			[candidate.contentView
				keyUp:[NSEvent keyEventWithType:NSEventTypeKeyUp
											 location:NSZeroPoint
										modifierFlags:0
											timestamp:0
										 windowNumber:candidate.windowNumber
											  context:nil
										   characters:@"a"
						  charactersIgnoringModifiers:@"a"
											isARepeat:NO
											  keyCode:0]];
			break;
		}
	}
	if (context.pollEvents() != platform::EventLoopResult::Succeeded)
		return false;
	while (context.nextEvent(event))
		if (event.is<platform::KeyReleased>())
			return event.metadata.window == second.id();
	return false;
}

int main(int argc, char **argv) {
	@autoreleasepool {
		ladybyte::platform::Context platform;
		if (argc > 1 && std::string_view(argv[1]) == "--context")
			return testContextEvents(platform) ? 0 : 10;
		Application app{platform};
		if (!app.start())
			return 1;
		auto id1 = app.open({.title = "Ladybyte event test A"});
		auto id2 = app.open({.title = "Ladybyte event test B"});
		if (!id1 || !id2 || !app.frame())
			return 2;
		const int firstWidth = app.window(id1)->width;
		NSWindow *window = nil;
		for (NSWindow *candidate in NSApp.windows)
			if ([candidate.title isEqual:@"Ladybyte event test B"])
				window = candidate;
		if (!window)
			return 3;
		[window setContentSize:NSMakeSize(420, 360)];
		auto view = (NSTextView *) window.contentView;
		[view setMarkedText:@"に"
			   selectedRange:NSMakeRange(1, 0)
			replacementRange:NSMakeRange(NSNotFound, 0)];
		[view insertText:@"日" replacementRange:NSMakeRange(NSNotFound, 0)];
		const NSPoint pointerLocation = NSMakePoint(10, 20);
		const NSPoint expectedPointer = [view convertPoint:pointerLocation fromView:nil];
		[view mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved
											location:pointerLocation
									   modifierFlags:0
										   timestamp:0
										windowNumber:window.windowNumber
											 context:nil
										 eventNumber:0
										  clickCount:0
											pressure:0]];
		[view keyUp:[NSEvent keyEventWithType:NSEventTypeKeyUp
										   location:NSZeroPoint
									  modifierFlags:0
										  timestamp:0
									   windowNumber:window.windowNumber
											context:nil
										 characters:@"a"
						charactersIgnoringModifiers:@"a"
										  isARepeat:NO
											keyCode:0]];
		bool text = false, marked = false, key = false, pointer = false;
		auto listener = app.events().subscribe([&](const Event &e) {
			if (e.metadata.window != id2)
				return;
			if (auto p = e.get<TextInput>())
				text |= p->text == "日";
			if (auto p = e.get<TextCompositionUpdated>())
				marked |= p->text == "に";
			key |= e.get<KeyReleased>() != nullptr;
			if (auto p = e.get<MouseMoved>())
				pointer |= p->position.x == expectedPointer.x &&
						   p->position.y == expectedPointer.y;
		});
		if (!app.frame() || app.window(id2)->width != 420 ||
			app.window(id1)->width != firstWidth)
			return 4;
		if (!text || !marked || !key || !pointer)
			return 5;
		if (app.window(id2)->pixelWidth != 420 * window.backingScaleFactor)
			return 6;
		auto cancel = app.events().subscribe<WindowCloseRequested>(
			[](auto &, DispatchContext &c) { c.preventDefault(); });
		[window performClose:nil];
		if (!app.frame() || app.backend(id2) != WindowBackend::Cocoa)
			return 7;
		cancel.reset();
		[window performClose:nil];
		if (!app.frame() || app.backend(id2) != WindowBackend::Automatic)
			return 8;
		auto		 q = app.publisher();
		TestThread worker([q] {
			std::this_thread::sleep_for(50ms);
			q->publish({ApplicationQuitRequested{}});
		});
		auto		 before = eventTime();
		if (!app.run(Execution::eventDriven, {}, 2s) ||
			eventTime() - before > 1s)
			return 9;
	}
}
