#include <ladybyte/app/detail/surface.h>
#import <QuartzCore/QuartzCore.h>
#import <AppKit/AppKit.h>

using namespace ladybyte::core;
using ladybyte::app::detail::Surface;

static std::string utf8(id value) {
    NSString *string =
        [value isKindOfClass:NSAttributedString.class] ? [value string] : value;
    return string ? std::string(string.UTF8String ?: "",
                                [string lengthOfBytesUsingEncoding:NSUTF8StringEncoding])
                  : "";
}

static unsigned physical(unsigned key) {
    constexpr unsigned codes[] = {4,  22, 7,   9,   11,  10, 29,  27,  6,   25,  0,  5,  20,
                                  26, 8,  21,  28,  23,  30, 31,  32,  33,  35,  34, 46, 38,
                                  36, 45, 37,  39,  48,  18, 24,  47,  12,  19,  40, 15, 13,
                                  52, 14, 51,  49,  54,  56, 17,  16,  55,  43,  44, 53, 42,
                                  0,  41, 231, 227, 225, 57, 226, 224, 229, 230, 228};
    if (key < std::size(codes) && codes[key])
        return codes[key];
    if (key >= 123 && key <= 126)
        return key == 123 ? 80 : key == 124 ? 79 : key == 125 ? 81 : 82;
    return 0x10000 + key;
}

@interface LBContent : NSTextView <NSWindowDelegate>
@property(nonatomic, assign) Surface *target;
@end

@implementation LBContent
- (BOOL)isFlipped {
    return YES;
}
- (BOOL)acceptsFirstResponder {
    return YES;
}
- (void)geometry {
    if (!_target)
        return;
    auto size = self.bounds.size;
    auto pixels = [self convertRectToBacking:self.bounds].size;
    _target->emit(WindowScaleChanged{self.window.backingScaleFactor});
    _target->emit(WindowResized{int(size.width), int(size.height)});
    _target->emit(FramebufferResized{int(pixels.width), int(pixels.height)});
}
- (BOOL)windowShouldClose:(NSWindow *)window {
    return !_target || !_target->requestClose();
}
- (void)windowDidResize:(NSNotification *)n {
    [self geometry];
}
- (void)windowDidChangeBackingProperties:(NSNotification *)n {
    [self geometry];
}
- (void)windowDidBecomeKey:(NSNotification *)n {
    if (_target)
        _target->emit(WindowFocused{});
}
- (void)windowDidResignKey:(NSNotification *)n {
    if (_target)
        _target->emit(WindowUnfocused{});
}
- (void)windowDidMiniaturize:(NSNotification *)n {
    if (_target)
        _target->emit(WindowMinimized{});
}
- (void)windowDidDeminiaturize:(NSNotification *)n {
    if (_target)
        _target->emit(WindowRestored{});
}
- (void)windowDidMove:(NSNotification *)n {
    auto rect = [self.window contentRectForFrameRect:self.window.frame];
    if (_target)
        _target->emit(
            WindowMoved{int(NSMinX(rect)),
                        int(NSMaxY(NSScreen.screens.firstObject.frame) - NSMaxY(rect))});
}
- (void)activation:(NSNotification *)n {
    if (!_target)
        return;
    if ([n.name isEqual:NSApplicationDidBecomeActiveNotification])
        _target->emit(ApplicationActivated{});
    else
        _target->emit(ApplicationDeactivated{});
}
- (void)flagsChanged:(NSEvent *)event {
    auto key = physical(event.keyCode);
    unsigned mods = (event.modifierFlags >> 17) & 15;
    if (_target && key >= 224 && key <= 231) {
        unsigned bit = key % 4;
        if (mods & (1u << (bit < 2 ? 1 - bit : bit)))
            _target->emit(KeyPressed{key, 0, mods});
        else
            _target->emit(KeyReleased{key, 0, mods});
    }
    [super flagsChanged:event];
}
- (void)keyDown:(NSEvent *)event {
    if (!_target)
        return;
    unsigned key = physical(event.keyCode),
             logical = event.charactersIgnoringModifiers.length
                           ? [event.charactersIgnoringModifiers characterAtIndex:0]
                           : 0;
    unsigned mods = (event.modifierFlags >> 17) & 15;
    if (event.isARepeat)
        _target->emit(KeyRepeated{key, logical, mods});
    else
        _target->emit(KeyPressed{key, logical, mods});
    [self interpretKeyEvents:@[ event ]];
}
- (void)keyUp:(NSEvent *)event {
    unsigned logical = event.charactersIgnoringModifiers.length
                           ? [event.charactersIgnoringModifiers characterAtIndex:0]
                           : 0;
    if (_target)
        _target->emit(KeyReleased{physical(event.keyCode), logical,
                                  unsigned((event.modifierFlags >> 17) & 15)});
}
- (void)insertText:(id)value replacementRange:(NSRange)range {
    if (!_target)
        return;
    if (self.hasMarkedText) {
        [super unmarkText];
        _target->emit(TextCompositionEnded{});
    }
    self.string = @"";
    _target->emit(TextInput{utf8(value)});
}
- (void)setMarkedText:(id)value
        selectedRange:(NSRange)selection
     replacementRange:(NSRange)range {
    if (!_target)
        return;
    if (!self.hasMarkedText)
        _target->emit(TextCompositionStarted{});
    [super setMarkedText:value selectedRange:selection replacementRange:range];
    _target->emit(TextCompositionUpdated{utf8(value)});
}
- (void)unmarkText {
    if (_target && self.hasMarkedText)
        _target->emit(TextCompositionCancelled{});
    [super unmarkText];
    self.string = @"";
}
- (ladybyte::core::Point)position:(NSEvent *)e {
    NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
    return {p.x, p.y};
}
- (void)mouseMoved:(NSEvent *)e {
    if (_target)
        _target->motion([self position:e]);
}
- (void)mouseDragged:(NSEvent *)e {
    [self mouseMoved:e];
}
- (void)rightMouseDragged:(NSEvent *)e {
    [self mouseMoved:e];
}
- (void)otherMouseDragged:(NSEvent *)e {
    [self mouseMoved:e];
}
- (void)mouseDown:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonPressed{Button::left, [self position:e]}, 1);
}
- (void)mouseUp:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonReleased{Button::left, [self position:e]}, 1);
}
- (void)rightMouseDown:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonPressed{Button::right, [self position:e]}, 1);
}
- (void)rightMouseUp:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonReleased{Button::right, [self position:e]}, 1);
}
- (void)otherMouseDown:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonPressed{Button::middle, [self position:e]}, 1);
}
- (void)otherMouseUp:(NSEvent *)e {
    if (_target)
        _target->emit(MouseButtonReleased{Button::middle, [self position:e]}, 1);
}
- (void)scrollWheel:(NSEvent *)e {
    if (_target)
        _target->emit(MouseScrolled{{-e.scrollingDeltaX, -e.scrollingDeltaY},
                                    e.hasPreciseScrollingDeltas ? ScrollUnit::pixels
                                                                : ScrollUnit::lines},
                      1);
}
@end

namespace ladybyte::app::detail {
struct CocoaWaiter final : Waiter {
    std::atomic_bool pending{};
    void wake() noexcept override {
        if (pending.exchange(true))
            return;
        @autoreleasepool {
            [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                                location:NSZeroPoint
                                           modifierFlags:0
                                               timestamp:0
                                            windowNumber:0
                                                 context:nil
                                                 subtype:0
                                                   data1:0
                                                   data2:0]
                     atStart:NO];
        }
    }
    bool wait(Nanoseconds timeout, std::span<Surface *>) override {
        @autoreleasepool {
            if (pending.exchange(false))
                return true;
            NSDate *until = [NSDate
                dateWithTimeIntervalSinceNow:std::chrono::duration<double>(timeout).count()];
            [NSApp nextEventMatchingMask:NSEventMaskAny
                               untilDate:until
                                  inMode:NSDefaultRunLoopMode
                                 dequeue:NO];
            return true;
        }
    }
};
std::shared_ptr<Waiter> createWaiter() { return std::make_shared<CocoaWaiter>(); }

struct Desktop final : Surface {
    Desktop() : Surface(WindowBackend::Cocoa) {}
    NSWindow *window = nil;
    LBContent *view = nil;
    ~Desktop() override {
        @autoreleasepool {
            if (view)
                [NSNotificationCenter.defaultCenter removeObserver:view];
            view.target = nullptr;
            window.delegate = nil;
            [window close];
        }
    }
    void attached() override {
        @autoreleasepool {
            view = [[LBContent alloc] initWithFrame:window.contentView.bounds];
            view.target = this;
            view.drawsBackground = NO;
            view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
            window.delegate = view;
            window.acceptsMouseMovedEvents = YES;
            window.contentView = view;
            [window makeFirstResponder:view];
            [view geometry];
            if (window.keyWindow)
                emit(WindowFocused{});
            if (NSApp.active)
                emit(ApplicationActivated{});
            for (NSString *name in @[
                     NSApplicationDidBecomeActiveNotification,
                     NSApplicationDidResignActiveNotification
                 ])
                [NSNotificationCenter.defaultCenter addObserver:view
                                                       selector:@selector(activation:)
                                                           name:name
                                                         object:NSApp];
        }
    }
    CALayer *frameLayer = nil;
    Presentation present(PixelBuffer p) override {
        @autoreleasepool {
            auto data = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(p.bytes.data()), p.bytes.size());
            if (!data) return Presentation::failed;
            auto provider = CGDataProviderCreateWithCFData(data);
            CFRelease(data);
            if (!provider) return Presentation::failed;
            auto space = CGColorSpaceCreateDeviceRGB();
            auto image = CGImageCreate(p.width,p.height,8,32,p.stride,space,
                kCGBitmapByteOrder32Host | (uint32_t)kCGImageAlphaPremultipliedFirst,
                provider,nullptr,false,kCGRenderingIntentDefault);
            CGColorSpaceRelease(space);
            CGDataProviderRelease(provider);
            if (!image) return Presentation::failed;
            NSView *host = window.contentView; host.wantsLayer = YES;
            [CATransaction begin];
            [CATransaction setDisableActions:YES];
            if (!frameLayer) {
                frameLayer = [CALayer layer];
                [host.layer addSublayer:frameLayer];
            }
            frameLayer.frame = host.bounds;
            frameLayer.contents = (__bridge ::id)image;
            [CATransaction commit];
            CGImageRelease(image);
            return host ? Presentation::presented : Presentation::unavailable;
        }
    }
    bool poll() override {
        @autoreleasepool {
            while (NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                       untilDate:nil
                                                          inMode:NSDefaultRunLoopMode
                                                         dequeue:YES]) {
                [NSApp sendEvent:event];
            }
            [NSApp updateWindows];
            return window.visible || window.miniaturized || NSApp.hidden;
        }
    }
};
Owned createNative(const WindowConfig &config) {
    if (!NSThread.isMainThread)
        return {};
    if (config.backend != WindowBackend::Automatic && config.backend != WindowBackend::Cocoa)
        return {};
    @autoreleasepool {
        NSString *title = [NSString stringWithUTF8String:config.title.c_str()];
        if (!title)
            return {};
        if (!NSApp) {
            [NSApplication sharedApplication];
            [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
            [NSApp finishLaunching];
        }
        auto surface = std::make_unique<Desktop>();
        surface->window = [[NSWindow alloc]
            initWithContentRect:NSMakeRect(0, 0, config.width, config.height)
                      styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                        backing:NSBackingStoreBuffered
                          defer:NO];
        if (!surface->window)
            return {};
        surface->window.releasedWhenClosed = NO;
        surface->window.title = title;
        [surface->window center];
        [surface->window makeKeyAndOrderFront:nil];
        return surface;
    }
}

} // namespace ladybyte::app::detail
