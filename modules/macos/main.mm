#include <ladybyte/ui.h>
#include <ladybyte/ui/startup.h>
#include <cstdlib>

#import <dispatch/dispatch.h>
#include <memory>

#include "../ui/portable/bridge.h"
#import "appkit_host.h"
#include "application.h"

#import "startup_panel.h"

@interface LBMacAppearanceHost : NSView
@property(nonatomic,copy) void (^appearanceChanged)(void);
@property(nonatomic,copy) void (^presentationChanged)(void);
@end
@implementation LBMacAppearanceHost
- (void)viewDidMoveToWindow {
  [super viewDidMoveToWindow];
  if(self.presentationChanged)self.presentationChanged();
}
- (void)viewDidChangeEffectiveAppearance {
  [super viewDidChangeEffectiveAppearance];
  if(self.appearanceChanged)self.appearanceChanged();
}
@end

@interface LBMacApplication : NSObject <NSApplicationDelegate, NSWindowDelegate> {
  std::unique_ptr<ladybyte::ui::Context> _context;
  NSWindow* _window;
  bool _ownsHost;
  bool _viewportQueued;
  bool _confirmedTermination;
  bool _windowClosed;
  LBStartupPanel* _startup;
}
- (bool)syncViewport;
- (void)mountApp:(NSString*)name;
- (void)queueViewport;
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
  auto* appearanceHost=[[LBMacAppearanceHost alloc] initWithFrame:_window.contentView.bounds];
  appearanceHost.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
  _window.contentView=appearanceHost;
  __weak LBMacApplication* weakAppearanceOwner=self;
  appearanceHost.presentationChanged=^{ [weakAppearanceOwner queueViewport]; };
  appearanceHost.appearanceChanged=^{
    dispatch_async(dispatch_get_main_queue(), ^{
      LBMacApplication* owner=weakAppearanceOwner;
      if(!owner||!owner->_ownsHost||!owner->_context)return;
      try {
        ladybyte::ui::portable_detail::projectTheme(owner->_context->activeTheme().get());
      } catch(const std::exception& e) {ladybyte::ui::appkit_detail::showError(e.what());}
    });
  };
  _window.releasedWhenClosed = NO;
  _window.acceptsMouseMovedEvents = YES;
  _window.delegate = self;
  _window.title = name;
  _window.contentMinSize = NSMakeSize(360, 280);
  [_window center];
  NSString* settingsPath=[NSBundle.mainBundle pathForResource:@"LadybyteSplash" ofType:@"plist"];
  auto* settings=settingsPath?[NSDictionary dictionaryWithContentsOfFile:settingsPath]:nil;
  if(settings) {
    _startup=[[LBStartupPanel alloc] initWithSettings:settings name:name];
    [_startup orderFront:nil];[_startup displayIfNeeded];
    if (@available(macOS 14.0, *)) [NSApp activate];
    else [NSApp activateIgnoringOtherApps:YES];
    __weak LBMacApplication* weakSelf=self;
    dispatch_async(dispatch_get_main_queue(), ^{
      LBMacApplication* application=weakSelf;
      if(application&&application->_startup)[application mountApp:name];
    });
  } else [self mountApp:name];
}
- (void)mountApp:(NSString*)name {
  LBStartupPanel* splash=_startup;
  std::unique_ptr<ladybyte::startup::Session> session;
  if(splash)session=std::make_unique<ladybyte::startup::Session>([splash](const ladybyte::startup::Update& value) {
    [splash report:value.fraction.value_or(0) known:value.fraction.has_value()
      message:[NSString stringWithUTF8String:value.message.c_str()]];
  });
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
    __weak LBMacApplication* weakSelf = self;
    _context->nativeActions.setExitHandler([weakSelf] {
      // A confirmation button may run within a widget callback. Terminate
      // only after it returns, and do not deliver the same veto twice.
      dispatch_async(dispatch_get_main_queue(), ^{
        LBMacApplication* application = weakSelf;
        if (!application) return;
        application->_confirmedTermination = true;
        [NSApp terminate:nil];
      });
    });
    NSWindow* window = _window;
    _context->onDocumentTitle = [window, name](const std::optional<std::string>& title) {
      window.title = title ? ([NSString stringWithUTF8String:title->c_str()] ?: name) : name;
    };
    [self syncViewport];
    LB_PROJECT::mountApplication(*_context);
    _context->update();
    ladybyte::ui::appkit_detail::resizeHost();
  } catch (const std::exception& e) {
    _context.reset();
    // Even a missing bundled resource must have a visible explanation.
    if (_ownsHost) {
      ladybyte::ui::appkit_detail::showError(e.what());
    } else {
      NSLog(@"Ladybyte: %s", e.what());
      session.reset();
      [_startup orderOut:nil];_startup=nil;
      NSAlert* alert = [[NSAlert alloc] init];
      alert.messageText = @"Unable to mount Ladybyte";
      alert.informativeText = [NSString stringWithUTF8String:e.what()] ?: @"Unknown error";
      [alert runModal];
      [NSApp terminate:nil];
      return;
    }
  }
  session.reset();
  [_window makeKeyAndOrderFront:nil];
  [_startup orderOut:nil];_startup=nil;
  [self queueViewport];
  if (@available(macOS 14.0, *)) {
    [NSApp activate];
  } else {
    [NSApp activateIgnoringOtherApps:YES];
  }
}

- (bool)syncViewport {
  auto* view = _window.contentView;
  const NSSize size = view.bounds.size;
  const NSEdgeInsets insets = view.safeAreaInsets;
  return ladybyte::ui::portable_detail::publishViewport({{float(size.width), float(size.height)},
    {float(insets.left), float(insets.top), float(insets.right), float(insets.bottom)}, float(_window.backingScaleFactor)});
}

- (void)queueViewport {
  if (!_context || _viewportQueued) {
    return;
  }
  _viewportQueued = true;
  __weak LBMacApplication* weakSelf = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    LBMacApplication* application = weakSelf;
    if (!application) {
      return;
    }
    application->_viewportQueued = false;
    if (!application->_context) {
      return;
    }
    try {
      if ([application syncViewport]) {
        application->_context->update();
        ladybyte::ui::appkit_detail::resizeHost();
      } else if(application->_ownsHost) {
        // Presentation can change without altering viewport metrics.
        ladybyte::ui::appkit_detail::refreshDisplayMedia();
      }
    } catch (const std::exception& e) {
      ladybyte::ui::appkit_detail::showError(e.what());
    }
  });
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification {
  [self queueViewport];
}

- (void)windowDidResize:(NSNotification*)notification {
  (void)notification;
  [self queueViewport];
}

- (void)windowDidUpdate:(NSNotification*)notification {
  (void)notification;
  [self queueViewport];
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification {
  (void)notification;
  [self queueViewport];
}

- (void)windowDidExitFullScreen:(NSNotification*)notification {
  (void)notification;
  [self queueViewport];
}

- (BOOL)allowNativeAction:(ladybyte::ui::NativeAction)action {
  if (!_context || _confirmedTermination) return YES;
  try {
    if (_context->nativeActions.dispatch(action)) return YES;
    // A listener can open an existing reactive confirmation dialog.
    _context->update();
    ladybyte::ui::appkit_detail::resizeHost();
  } catch (const std::exception& e) {
    NSLog(@"Ladybyte native action: %s", e.what());
  } catch (...) {
    NSLog(@"Ladybyte native action failed");
  }
  return NO;
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
  (void)sender;
  return [self allowNativeAction:ladybyte::ui::NativeAction::Close];
}

- (void)windowWillClose:(NSNotification*)notification {
  (void)notification;
  _windowClosed = true;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender {
  (void)sender;
  // A last-window Close has already passed the veto. AppKit follows it with
  // a separate quit callback, which must not display a second confirmation.
  if (_windowClosed || _confirmedTermination) return NSTerminateNow;
  return [self allowNativeAction:ladybyte::ui::NativeAction::Quit]
    ? NSTerminateNow : NSTerminateCancel;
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
