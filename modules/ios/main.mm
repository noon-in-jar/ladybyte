#import <UIKit/UIKit.h>
#include <ladybyte/ui/context.h>
#include <application.h>

using namespace ladybyte::ui;
using declarative::Description;

static NSString* stringValue(const std::string& value) {
  return [NSString stringWithUTF8String:value.c_str()];
}

@interface LBController : UIViewController {
  std::vector<Description::Render> _components;
  std::vector<std::function<void()>> _bindings;
  NSDictionary* _assets;
}
@end

@implementation LBController
- (void)refresh {
  for (auto& binding : _bindings) binding();
}

- (UIView*)mount:(const Description&)node {
  if (node.instantiate) {
    auto render = node.instantiate();
    _components.push_back(render);
    return [self mount:render()];
  }
  UIView* view;
  if (node.kind == Type::Panel) {
    UIStackView* stack = [[UIStackView alloc] init];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 12;
    for (const auto& child : node.children) {
      [stack addArrangedSubview:[self mount:child]];
    }
    view = stack;
  } else if (node.kind == Type::Label) {
    UILabel* label = [[UILabel alloc] init];
    label.numberOfLines = 0;
    label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    label.adjustsFontForContentSizeCategory = YES;
    view = label;
  } else if (node.kind == Type::Button) {
    UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem];
    button.configuration = [UIButtonConfiguration filledButtonConfiguration];
    auto click = node.click;
    __weak LBController* owner = self;
    [button addAction:[UIAction actionWithHandler:^(UIAction*) {
      if (click) click(Clicked{});
      [owner refresh];
    }] forControlEvents:UIControlEventPrimaryActionTriggered];
    view = button;
  } else if (node.kind == Type::Image) {
    NSString* path = _assets[stringValue(node.uri)];
    UIImage* image = path ? [UIImage imageWithContentsOfFile:
        [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:path]] : nil;
    if (!image) throw std::runtime_error("Missing image: " + node.uri);
    view = [[UIImageView alloc] initWithImage:image];
    view.contentMode = UIViewContentModeScaleAspectFit;
    view.accessibilityLabel = stringValue(node.alternative);
  } else {
    throw std::runtime_error("Unsupported Ladybyte iOS widget");
  }
  view.accessibilityIdentifier = stringValue(node.publicId);
  if (!node.accessible.empty()) view.accessibilityLabel = stringValue(node.accessible);
  _bindings.emplace_back([view, text = node.readText, visible = node.readVisible,
                          enabled = node.readEnabled] {
    if (visible) view.hidden = !visible();
    if (enabled && [view isKindOfClass:UIControl.class]) ((UIControl*)view).enabled = enabled();
    if (text) {
      NSString* value = stringValue(text());
      if ([view isKindOfClass:UILabel.class]) ((UILabel*)view).text = value;
      if ([view isKindOfClass:UIButton.class]) [(UIButton*)view setTitle:value forState:UIControlStateNormal];
    }
  });
  return view;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  _assets = [NSDictionary dictionaryWithContentsOfFile:
      [NSBundle.mainBundle pathForResource:@"LadybyteAssets" ofType:@"plist"]];
  UIView* root;
  try {
    Context context;
    LB_PROJECT::mountApplication(context);
    root = [self mount:context.root.value()];
    [self refresh];
  } catch (const std::exception& error) {
    UILabel* message = [[UILabel alloc] init];
    message.numberOfLines = 0;
    message.text = stringValue(error.what());
    NSLog(@"Ladybyte: %@", message.text);
    root = message;
  }
  root.translatesAutoresizingMaskIntoConstraints = NO;
  [self.view addSubview:root];
  UILayoutGuide* area = self.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [root.topAnchor constraintEqualToAnchor:area.topAnchor constant:24],
    [root.leadingAnchor constraintEqualToAnchor:area.leadingAnchor constant:24],
    [root.trailingAnchor constraintEqualToAnchor:area.trailingAnchor constant:-24]
  ]];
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
