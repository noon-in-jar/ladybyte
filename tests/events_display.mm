#import <AppKit/AppKit.h>
#include <ladybyte/app/application.h>

using namespace ladybyte::app;
using namespace ladybyte::core;
using namespace std::chrono_literals;

int main() {
    @autoreleasepool {
        Application app;
        if (!app.start())
            return 1;
        auto id1 = app.open({.title = "Ladybyte event test A"});
        auto id2 = app.open({.title = "Ladybyte event test B"});
        if (!id1 || !id2 || !app.frame())
            return 2;
        NSWindow *window = nil;
        for (NSWindow *candidate in NSApp.windows)
            if ([candidate.title isEqual:@"Ladybyte event test B"])
                window = candidate;
        if (!window)
            return 3;
        [window setContentSize:NSMakeSize(420, 360)];
        auto view = (NSTextView *)window.contentView;
        [view setMarkedText:@"に"
               selectedRange:NSMakeRange(1, 0)
            replacementRange:NSMakeRange(NSNotFound, 0)];
        [view insertText:@"日" replacementRange:NSMakeRange(NSNotFound, 0)];
        [view mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved
                                            location:NSMakePoint(10, 20)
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
            if (e.window != id2)
                return;
            if (auto p = e.get<TextInput>())
                text |= p->text == "日";
            if (auto p = e.get<TextCompositionUpdated>())
                marked |= p->text == "に";
            key |= e.get<KeyReleased>() != nullptr;
            if (auto p = e.get<MouseMoved>())
                pointer |= p->position.x == 10 && p->position.y == 340;
        });
        if (!app.frame() || app.window(id2)->width != 420 || app.window(id1)->width != 800)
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
        auto q = app.publisher();
        std::jthread worker([q] {
            std::this_thread::sleep_for(50ms);
            q->publish({ApplicationQuitRequested{}});
        });
        auto before = eventTime();
        if (!app.run(Execution::eventDriven, {}, 2s) || eventTime() - before > 1s)
            return 9;
    }
}
