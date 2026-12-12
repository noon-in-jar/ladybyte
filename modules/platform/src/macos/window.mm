#include "surface.h"
#import <AppKit/AppKit.h>

namespace ladybyte::app::detail {

struct Desktop final : Surface {
    Desktop() : Surface(WindowBackend::Cocoa) {}
    NSWindow* window = nil;
    ~Desktop() override { [window close]; }

    bool poll() override {
        @autoreleasepool {
            while (NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]) {
                [NSApp sendEvent:event];
            }
            [NSApp updateWindows];
            return window.visible || window.miniaturized;
        }
    }
};

Owned createNative(const WindowConfig& config) {
    if (config.backend != WindowBackend::Automatic && config.backend != WindowBackend::Cocoa)
        return {};
    @autoreleasepool {
        NSString* title = [NSString stringWithUTF8String:config.title.c_str()];
        if (!title) return {};
        if (!NSApp) {
            [NSApplication sharedApplication];
            [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
            [NSApp finishLaunching];
        }
        auto surface = std::make_unique<Desktop>();
        surface->window = [[NSWindow alloc]
            initWithContentRect:NSMakeRect(0, 0, config.width, config.height)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable
            backing:NSBackingStoreBuffered defer:NO];
        if (!surface->window) return {};
        surface->window.releasedWhenClosed = NO;
        surface->window.title = title;
        [surface->window center];
        [surface->window makeKeyAndOrderFront:nil];
        return surface;
    }
}

} // namespace ladybyte::app::detail
