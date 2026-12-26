#import "uikit_host.h"
#include <ladybyte/ui.h>
#include <application.h>

@interface LBController : UIViewController {
  std::unique_ptr<ladybyte::ui::Context> _context;
  bool _ownsHost;
}
- (void)tearDown;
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

@interface LBApp : UIResponder <UIApplicationDelegate>
@end
@implementation LBApp
@end

int main(int argc, char** argv) {
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil, NSStringFromClass(LBApp.class));
  }
}
