#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

#include <detail/display.h>

#include <utility>

namespace ladybyte::platform::detail {

core::u64 desktopPrimaryDisplay() {
  return static_cast<core::u64>(CGMainDisplayID());
}

std::vector<NativeDisplayDescriptor> desktopDisplayDescriptors() {
  std::vector<NativeDisplayDescriptor> displays;

  @autoreleasepool {
    NSArray<NSScreen *> *screens = NSScreen.screens;

    displays.reserve(screens.count);

    for (NSScreen *screen in screens) {
      NSNumber *number = screen.deviceDescription[@"NSScreenNumber"];

      if (number == nil)
        continue;

      NativeDisplayDescriptor descriptor{};

      descriptor.nativeId = number.unsignedIntValue;

      if (@available(macOS 10.15, *)) {
        NSString *name = screen.localizedName;

        if (const char *utf8 = name.UTF8String)
          descriptor.name = utf8;
      }

      displays.push_back(std::move(descriptor));
    }
  }

  return displays;
}

} // namespace ladybyte::platform::detail
