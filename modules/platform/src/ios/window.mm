#include "surface.h"
#import <UIKit/UIKit.h>

namespace ladybyte::app::detail {

struct Mobile final : Surface {
    Mobile() : Surface(WindowBackend::UIKit) {}
    UIWindow* window = nil;
    ~Mobile() override { window.hidden = YES; }
    bool poll() override { return !window.hidden && window.windowScene != nil; }
};

Owned createNative(const WindowConfig& config) {
    if (!config.host || (config.backend != WindowBackend::Automatic &&
                         config.backend != WindowBackend::UIKit))
        return {};
    if (@available(iOS 13.0, *)) {
        auto scene = (__bridge UIWindowScene*)config.host;
        auto surface = std::make_unique<Mobile>();
        surface->window = [[UIWindow alloc] initWithWindowScene:scene];
        if (!surface->window) return {};
        surface->window.rootViewController = [UIViewController new];
        surface->window.backgroundColor = UIColor.blackColor;
        [surface->window makeKeyAndVisible];
        return surface;
    }
    return {};
}

} // namespace ladybyte::app::detail
