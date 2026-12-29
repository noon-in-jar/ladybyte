#include <ladybyte/application/splash.h>
#import "../../macos/startup_panel.h"

namespace ladybyte::application::detail {
  namespace {
    class AppKitSplash final : public NativeStartupSurface {
      LBStartupPanel* panel_;
    public:
      explicit AppKitSplash(LBStartupPanel* panel):panel_(panel){}
      ~AppKitSplash() override { @autoreleasepool { [panel_ orderOut:nil]; } }
      void report(const startup::Update& value) override {
        @autoreleasepool {
          [panel_ report:value.fraction.value_or(0) known:value.fraction.has_value()
            message:[NSString stringWithUTF8String:value.message.c_str()]];
        }
      }
    };
  }
  std::unique_ptr<NativeStartupSurface> platformStartupSurface(const SplashOptions& options) {
    @autoreleasepool {
      if(!NSThread.isMainThread)return {};
      [NSApplication sharedApplication];
      auto hex=[](graphics::Color c) {
        return [NSString stringWithFormat:@"#%02x%02x%02x",unsigned(c.red),unsigned(c.green),unsigned(c.blue)];
      };
      NSDictionary* settings=@{@"Background":hex(options.background),@"Foreground":hex(options.foreground),
        @"Progress":@(options.progress)};
      NSImage* logo=nil;
      if(!options.image.empty()) {
        logo=[[NSImage alloc] initWithData:[NSData dataWithBytes:options.image.data() length:options.image.size()]];
        if(!logo)return {};
      }
      NSString* name=[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleName"] ?: @"Ladybyte";
      auto* panel=[[LBStartupPanel alloc] initWithSettings:settings name:name logo:logo];
      if(!panel)return {};
      [panel orderFrontRegardless];[panel displayIfNeeded];
      [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
      if (@available(macOS 14.0, *)) [NSApp activate];
      else [NSApp activateIgnoringOtherApps:YES];
      return std::make_unique<AppKitSplash>(panel);
    }
  }
}
