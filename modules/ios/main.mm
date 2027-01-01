#import "uikit_host.h"
#import <dispatch/dispatch.h>
#include <ladybyte/ui.h>
#include <ladybyte/ui/startup.h>
#include <cstdlib>
#include <application.h>
#include "../ui/portable/bridge.h"

static UIColor* LBStartupColor(NSString* value, UIColor* fallback) {
  if(value.length!=7||![value hasPrefix:@"#"])return fallback;
  const auto rgb=std::strtoul(value.UTF8String+1,nullptr,16);
  return [UIColor colorWithRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0
                        blue:(rgb&255)/255.0 alpha:1];
}

@interface LBStartupView : UIView
- (instancetype)initWithSettings:(NSDictionary*)settings;
- (void)report:(double)value known:(BOOL)known message:(NSString*)message;
- (void)fail:(NSString*)message;
@end

@implementation LBStartupView {
  UILabel* _message;
  UIActivityIndicatorView* _busy;
  UIProgressView* _progress;
}
- (instancetype)initWithSettings:(NSDictionary*)settings {
  self=[super initWithFrame:CGRectZero];
  if(!self)return nil;
  self.backgroundColor=LBStartupColor(settings[@"Background"],UIColor.systemBackgroundColor);
  self.accessibilityViewIsModal=YES;
  UIColor* ink=LBStartupColor(settings[@"Foreground"],UIColor.labelColor);
  UIStackView* stack=[[UIStackView alloc] init];
  stack.axis=UILayoutConstraintAxisVertical;
  stack.alignment=UIStackViewAlignmentCenter;
  stack.spacing=16;
  stack.translatesAutoresizingMaskIntoConstraints=NO;
  NSString* path=[NSBundle.mainBundle pathForResource:@"LadybyteSplash" ofType:@"png"];
  UIImage* image=path?[UIImage imageWithContentsOfFile:path]:nil;
  if(image) {
    UIImageView* logo=[[UIImageView alloc] initWithImage:image];
    logo.contentMode=UIViewContentModeScaleAspectFit;
    [stack addArrangedSubview:logo];
    [NSLayoutConstraint activateConstraints:@[[logo.widthAnchor constraintEqualToConstant:160],
      [logo.heightAnchor constraintEqualToConstant:160]]];
  }
  if([settings[@"Progress"] boolValue]) {
    _busy=[[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
    _busy.color=ink;
    _busy.accessibilityLabel=@"Loading";
    [_busy startAnimating];
    [stack addArrangedSubview:_busy];
    _progress=[[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
    _progress.progressTintColor=ink;
    _progress.hidden=YES;
    [stack addArrangedSubview:_progress];
    [_progress.widthAnchor constraintEqualToConstant:220].active=YES;
  }
  _message=[[UILabel alloc] init];
  _message.text=@"Loading…";
  _message.textColor=ink;
  _message.numberOfLines=0;
  _message.textAlignment=NSTextAlignmentCenter;
  [stack addArrangedSubview:_message];
  [self addSubview:stack];
  [NSLayoutConstraint activateConstraints:@[[stack.centerXAnchor constraintEqualToAnchor:self.safeAreaLayoutGuide.centerXAnchor],
    [stack.centerYAnchor constraintEqualToAnchor:self.safeAreaLayoutGuide.centerYAnchor],
    [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:self.safeAreaLayoutGuide.leadingAnchor constant:24],
    [stack.trailingAnchor constraintLessThanOrEqualToAnchor:self.safeAreaLayoutGuide.trailingAnchor constant:-24]]];
  return self;
}
- (void)report:(double)value known:(BOOL)known message:(NSString*)message {
  if(message.length)_message.text=message;
  if(known) {
    [_busy stopAnimating];_busy.hidden=YES;
    _progress.hidden=NO;[_progress setProgress:float(value) animated:NO];
  } else {
    _progress.hidden=YES;_busy.hidden=NO;[_busy startAnimating];
  }
  [self setNeedsLayout];[self layoutIfNeeded];
}
- (void)fail:(NSString*)message {
  [_busy stopAnimating];_busy.hidden=YES;_progress.hidden=YES;
  _message.text=message?:@"Unable to open the application";
}
@end

@interface LBController : UIViewController {
  std::unique_ptr<ladybyte::ui::Context> _context;
  bool _ownsHost;
  bool _viewportQueued;
  bool _mountStarted;
  UIView* _appHost;
  LBStartupView* _startup;
}
- (void)tearDown;
- (void)mountApp;
- (void)dismissAppPopups;
- (void)queueViewport;
- (bool)syncViewport;
@end

@implementation LBController
- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  NSString* settingsPath=[NSBundle.mainBundle pathForResource:@"LadybyteSplash" ofType:@"plist"];
  auto* settings=settingsPath?[NSDictionary dictionaryWithContentsOfFile:settingsPath]:nil;
  if(settings) {
    // Separate native views ensure the retained application root never
    // removes or covers the startup overlay while it is being mounted.
    _appHost=[[UIView alloc] initWithFrame:self.view.bounds];
    _appHost.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:_appHost];
    _startup=[[LBStartupView alloc] initWithSettings:settings];
    _startup.frame=self.view.bounds;
    _startup.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:_startup];
  } else {
    _appHost=self.view;
    [self mountApp];
  }
}
- (void)mountApp {
  if(_mountStarted)return;
  _mountStarted=true;
  LBStartupView* splash=_startup;
  std::unique_ptr<ladybyte::startup::Session> session;
  if(splash)session=std::make_unique<ladybyte::startup::Session>([splash](const ladybyte::startup::Update& value) {
    [splash report:value.fraction.value_or(0) known:value.fraction.has_value()
      message:[NSString stringWithUTF8String:value.message.c_str()]];
  });
  auto* paths = [NSDictionary dictionaryWithContentsOfFile:
      [NSBundle.mainBundle pathForResource:@"LadybyteAssets" ofType:@"plist"]];
  try {
    auto* globals = [NSArray arrayWithContentsOfFile:
      [NSBundle.mainBundle pathForResource:@"LadybyteStyleSheets" ofType:@"plist"]];
    ladybyte::ui::ios_detail::bindHost(_appHost, paths, globals);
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
    else {
      NSLog(@"Ladybyte: %s", e.what());
      if(splash) {
        [splash fail:[NSString stringWithUTF8String:e.what()]];
        return;
      }
    }
  }
  session.reset();
  [_startup removeFromSuperview];_startup=nil;
}
- (void)viewDidLayoutSubviews {
  [super viewDidLayoutSubviews];
  if(_ownsHost) {
    ladybyte::ui::ios_detail::layoutPopups();
    ladybyte::ui::ios_detail::pointerLayoutChanged();
  }
  [self queueViewport];
}
- (void)traitCollectionDidChange:(UITraitCollection*)previousTraitCollection {
  [super traitCollectionDidChange:previousTraitCollection];
  if(!_ownsHost||!_context)return;
  // Refresh actual scene screen facts even when dimensions are unchanged.
  if(previousTraitCollection.displayScale!=self.traitCollection.displayScale||
     previousTraitCollection.displayGamut!=self.traitCollection.displayGamut)[self queueViewport];
  if(previousTraitCollection.userInterfaceStyle==self.traitCollection.userInterfaceStyle)return;
  __weak LBController* weakSelf=self;
  dispatch_async(dispatch_get_main_queue(), ^{
    LBController* controller=weakSelf;
    if(!controller||!controller->_ownsHost||!controller->_context)return;
    try {
      ladybyte::ui::portable_detail::projectTheme(controller->_context->activeTheme().get());
    } catch (const std::exception& e) {ladybyte::ui::ios_detail::showError(e.what());}
  });
}
- (void)viewSafeAreaInsetsDidChange {
  [super viewSafeAreaInsetsDidChange];
  [self queueViewport];
}
- (void)viewDidAppear:(BOOL)animated {
  [super viewDidAppear:animated];
  if(_startup&&!_mountStarted) {
    __weak LBController* weakSelf=self;
    dispatch_async(dispatch_get_main_queue(), ^{
      LBController* controller=weakSelf;
      if(controller&&controller->_startup)[controller mountApp];
    });
  }
  [self queueViewport];
}
- (void)viewDidDisappear:(BOOL)animated {
  [super viewDidDisappear:animated];
  // Window attachment can change without a new viewport size.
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
      if ([controller syncViewport]) {
        if(controller->_ownsHost)ladybyte::ui::ios_detail::pointerLayoutChanged();
        controller->_context->update();
      } else if(controller->_ownsHost) {
        // A screen/gamut change need not change viewport metrics.
        ladybyte::ui::ios_detail::refreshDisplayMedia();
      }
    } catch (const std::exception& e) {
      ladybyte::ui::ios_detail::showError(e.what());
    }
  });
}
- (void)dismissAppPopups {
  if(_ownsHost)ladybyte::ui::ios_detail::dismissPopups(_appHost);
}
- (void)tearDown {
  // Tear down the retained C++ tree and callback registry before the views.
  _context.reset();
  [_startup removeFromSuperview];_startup=nil;_mountStarted=true;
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
- (void)windowScene:(UIWindowScene*)scene
    didUpdateCoordinateSpace:(id<UICoordinateSpace>)previousCoordinateSpace
        interfaceOrientation:(UIInterfaceOrientation)previousInterfaceOrientation
             traitCollection:(UITraitCollection*)previousTraitCollection {
  (void)scene;(void)previousCoordinateSpace;(void)previousInterfaceOrientation;(void)previousTraitCollection;
  [(LBController*)self.window.rootViewController queueViewport];
}
- (void)sceneWillResignActive:(UIScene*)scene {
  (void)scene;
  ladybyte::ui::ios_detail::cancelPointer();
  [(LBController*)self.window.rootViewController dismissAppPopups];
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
