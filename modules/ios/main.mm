#import "uikit_host.h"
#import <dispatch/dispatch.h>
#include <ladybyte/ui.h>
#include <application.h>
#include "../ui/portable/bridge.h"

@interface LBController : UIViewController {
  std::unique_ptr<ladybyte::ui::Context> _context;
  bool _ownsHost;
  bool _viewportQueued;
}
- (void)tearDown;
- (void)queueViewport;
- (bool)syncViewport;
@end

@implementation LBController
- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  auto* paths = [NSDictionary dictionaryWithContentsOfFile:
      [NSBundle.mainBundle pathForResource:@"LadybyteAssets" ofType:@"plist"]];
  try {
    auto* globals = [NSArray arrayWithContentsOfFile:
      [NSBundle.mainBundle pathForResource:@"LadybyteStyleSheets" ofType:@"plist"]];
    ladybyte::ui::ios_detail::bindHost(self.view, paths, globals);
    _ownsHost = true;
    _context = std::make_unique<ladybyte::ui::Context>();
    __weak LBController* controller = self;
    _context->onDocumentTitle = [controller](const std::optional<std::string>& title) {
      LBController* target = controller;
      target.title = title ? [NSString stringWithUTF8String:title->c_str()] : nil;
    };
    [self syncViewport];
    LB_PROJECT::mountApplication(*_context);
    _context->update();
  } catch (const std::exception& e) {
    _context.reset();
    if (_ownsHost) ladybyte::ui::ios_detail::showError(e.what());
    else NSLog(@"Ladybyte: %s", e.what());
  }
}
- (void)viewDidLayoutSubviews {
  [super viewDidLayoutSubviews];
  ladybyte::ui::ios_detail::layoutPopups();
  ladybyte::ui::ios_detail::pointerLayoutChanged();
  [self queueViewport];
}
- (void)viewSafeAreaInsetsDidChange {
  [super viewSafeAreaInsetsDidChange];
  [self queueViewport];
}
- (void)viewDidAppear:(BOOL)animated {
  [super viewDidAppear:animated];
  [self queueViewport];
}
- (bool)syncViewport {
  const CGSize size = self.view.bounds.size;
  const UIEdgeInsets insets = self.view.safeAreaInsets;
  return ladybyte::ui::portable_detail::publishViewport(
    {{float(size.width), float(size.height)},
     {float(insets.left), float(insets.top), float(insets.right), float(insets.bottom)}, float(self.view.window.screen.scale)});
}
- (void)queueViewport {
  if (!_context || _viewportQueued) return;
  _viewportQueued = true;
  __weak LBController* weakSelf = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    LBController* controller = weakSelf;
    if (!controller) return;
    controller->_viewportQueued = false;
    if (!controller->_context) return;
    try {
      if ([controller syncViewport]) controller->_context->update();
    } catch (const std::exception& e) {
      ladybyte::ui::ios_detail::showError(e.what());
    }
  });
}
- (void)tearDown {
  // Tear down the retained C++ tree and callback registry before the views.
  _context.reset();
  if (_ownsHost) {
    ladybyte::ui::ios_detail::releaseHost();
    _ownsHost = false;
  }
}
- (void)dealloc {
  _context.reset();
  if (_ownsHost) ladybyte::ui::ios_detail::releaseHost();
}
@end

@interface LBScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end
@implementation LBScene
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session
      options:(UISceneConnectionOptions*)options {
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
  self.window.rootViewController = [[LBController alloc] init];
  [self.window makeKeyAndVisible];
}
- (void)sceneWillResignActive:(UIScene*)scene {
  (void)scene;
  ladybyte::ui::ios_detail::cancelPointer();
  ladybyte::ui::ios_detail::dismissPopups(self.window.rootViewController.viewIfLoaded);
}
- (void)sceneDidDisconnect:(UIScene*)scene {
  (void)scene;
  // A disconnected scene must release the one active portable root before
  // a replacement scene starts. Backgrounding alone retains its Context.
  LBController* controller = (LBController*)self.window.rootViewController;
  [controller tearDown];
  self.window.rootViewController = nil;
  self.window = nil;
}
@end

// Observe native presses without a competing gesture recognizer; UIKit
// still sees and dispatches every original event.
@interface LBApplication : UIApplication
@end
@implementation LBApplication
- (void)sendEvent:(UIEvent*)event {
  ladybyte::ui::ios_detail::observePointerEvent(event);
  [super sendEvent:event];
}
@end

@interface LBApp : UIResponder <UIApplicationDelegate>
@end
@implementation LBApp
@end

int main(int argc, char** argv) {
  @autoreleasepool {
    return UIApplicationMain(argc, argv, NSStringFromClass(LBApplication.class), NSStringFromClass(LBApp.class));
  }
}
