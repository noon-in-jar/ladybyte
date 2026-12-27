#include <ladybyte/ui.h>

#include <memory>

#import "appkit_host.h"
#include "application.h"

@interface LBMacApplication : NSObject <NSApplicationDelegate> {
  std::unique_ptr<ladybyte::ui::Context> _context;
  NSWindow* _window;
  bool _ownsHost;
}
@end

@implementation LBMacApplication

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
  (void)notification;
  NSString* name = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleName"] ?: @"Ladybyte";
  NSMenu* menu = [[NSMenu alloc] init];
  NSMenuItem* applicationItem = [[NSMenuItem alloc] init];
  [menu addItem:applicationItem];
  NSMenu* applicationMenu = [[NSMenu alloc] initWithTitle:name];
  [applicationMenu addItemWithTitle:[@"Quit " stringByAppendingString:name]
                             action:@selector(terminate:)
                      keyEquivalent:@"q"];
  applicationItem.submenu = applicationMenu;
  NSApp.mainMenu = menu;

  _window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 800, 600)
                                        styleMask:NSWindowStyleMaskTitled
    | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                          backing:NSBackingStoreBuffered
                                            defer:NO];
  _window.releasedWhenClosed = NO;
  _window.title = name;
  _window.contentMinSize = NSMakeSize(360, 280);
  [_window center];
  NSView* host = _window.contentView;
  try {
    auto* paths = [NSDictionary
      dictionaryWithContentsOfFile:[NSBundle.mainBundle pathForResource:@"LadybyteAssets"
                                                                 ofType:@"plist"]];
    auto* globals =
      [NSArray arrayWithContentsOfFile:[NSBundle.mainBundle pathForResource:@"LadybyteStyleSheets"
                                                                     ofType:@"plist"]];
    ladybyte::ui::appkit_detail::bindHost(host, paths, globals);
    _ownsHost = true;
    _context = std::make_unique<ladybyte::ui::Context>();
    LB_PROJECT::mountApplication(*_context);
    _context->update();
  } catch (const std::exception& e) {
    _context.reset();
    // Even a missing bundled resource must have a visible explanation.
    if (_ownsHost) {
      ladybyte::ui::appkit_detail::showError(e.what());
    } else {
      NSLog(@"Ladybyte: %s", e.what());
      NSAlert* alert = [[NSAlert alloc] init];
      alert.messageText = @"Unable to mount Ladybyte";
      alert.informativeText = [NSString stringWithUTF8String:e.what()] ?: @"Unknown error";
      [alert runModal];
      [NSApp terminate:nil];
      return;
    }
  }
  [_window makeKeyAndOrderFront:nil];
  if (@available(macOS 14.0, *)) {
    [NSApp activate];
  } else {
    [NSApp activateIgnoringOtherApps:YES];
  }
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
  (void)sender;
  return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
  (void)notification;
  _context.reset();
  if (_ownsHost) {
    ladybyte::ui::appkit_detail::releaseHost();
    _ownsHost = false;
  }
}

- (void)dealloc {
  _context.reset();
  if (_ownsHost) {
    ladybyte::ui::appkit_detail::releaseHost();
  }
}

@end

int main() {
  @autoreleasepool {
    NSApplication* app = NSApplication.sharedApplication;
    [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    __attribute__((objc_precise_lifetime)) LBMacApplication* delegate =
      [[LBMacApplication alloc] init];
    app.delegate = delegate;
    [app run];
    app.delegate = nil;
    return 0;
  }
}
