#include "../ui/portable/bridge.h"

#include <ladybyte/ui/declarative.h>

#import <AvailabilityMacros.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>

#include "../ios/numeric_projection.h"
#include "../ios/style_tree.h"
#import "appkit_host.h"
#include "projection.h"

using namespace ladybyte::ui;

// Native target/action objects are retained by their widget records. Their
// blocks capture handles, not the widgets, so callbacks may replace the tree.
@interface LBMacAction : NSObject
@property (nonatomic, copy) void (^invoke)(void);
- (void)activate:(id)sender;
@end
@implementation LBMacAction

- (void)activate:(id)sender {
  (void)sender;
  auto action = self.invoke;
  if (action) {
    action();
  }
}

@end

@interface LBMacSlider : NSSlider
@property (nonatomic) BOOL trackingPointer;
@property (nonatomic, copy) void (^begin)(void);
@property (nonatomic, copy) void (^commit)(void);
@end
@implementation LBMacSlider

- (void)mouseDown:(NSEvent*)event {
  __attribute__((objc_precise_lifetime)) LBMacSlider* keepAlive = self;
  self.trackingPointer = YES;
  if (self.begin) {
    self.begin();
  }
  [super mouseDown:event];
  self.trackingPointer = NO;
  auto commit = self.commit;
  if (commit) {
    commit();
  }
}

@end

// NSImageView handles natural/contain/stretch. Cover crops the image using
// its original proportions instead of stretching it to the window aspect.
@interface LBMacImage : NSImageView
@property (nonatomic) BOOL cover;
@end
@implementation LBMacImage

- (void)drawRect:(NSRect)dirtyRect {
  if (!self.cover) {
    [super drawRect:dirtyRect];
    return;
  }
  NSImage* image = self.image;
  const NSRect bounds = self.bounds;
  if (!image || bounds.size.width <= 0 || bounds.size.height <= 0) {
    return;
  }
  const auto size = image.size;
  if (size.width <= 0 || size.height <= 0) {
    return;
  }
  const CGFloat scale = std::max(bounds.size.width / size.width, bounds.size.height / size.height);
  const CGFloat width = bounds.size.width / scale, height = bounds.size.height / scale;
  [image drawInRect:bounds
           fromRect:NSMakeRect((size.width - width) / 2, (size.height - height) / 2, width, height)
          operation:NSCompositingOperationSourceOver
           fraction:1
     respectFlipped:YES
              hints:nil];
}

@end

namespace ladybyte::ui::portable_detail {
  namespace {
    using ios_detail::BasicCssStyle;

    struct View {
        Type type;
        NSView* container;
        NSView* surface;
        NSView* content;
        NSControl* control = nil;
        NSTextField* caption = nil;
        LBMacAction* action = nil;
        NSFont* defaultFont = nil;
        NSColor* defaultText = nil;
        NSColor* defaultTrack = nil;
        BOOL defaultBordered = NO;
        NSBezelStyle defaultBezel{};
        NSArray<NSLayoutConstraint*>* constraints;
        NSArray<NSLayoutConstraint*>* rootConstraints;
        BasicCssStyle style;
        ios_detail::UniformBorder border;
        Orientation orientation = Orientation::Vertical;
        Box box;
        float spacing{};
        int parent{};
        std::vector<int> children;
        bool visible = true, enabled = true, checked = false;
        Range range;
        double value{};
        ios_detail::SliderGesture gesture;
        std::string text, source, alt, accessible;
    };

    __weak NSView* host;
    NSDictionary* assets;
    NSTextField* errorView;
    std::map<int, std::unique_ptr<View>> views;
    std::unique_ptr<ios_detail::StyleTree> styles;
    int serial = 0;
    int sceneRoot = 0;
    bool originalHostLayer = false;
    NSColor* originalHostBackground;

    void mainThread() {
      if (![NSThread isMainThread]) {
        throw std::logic_error("AppKit UI requires the main thread");
      }
    }

    NSString* stringValue(std::string_view value) {
      if (value.contains('\0')) {
        throw std::invalid_argument("Invalid AppKit string");
      }
      NSString* result = [[NSString alloc] initWithBytes:value.data()
                                                  length:value.size()
                                                encoding:NSUTF8StringEncoding];
      if (!result) {
        throw std::invalid_argument("Invalid AppKit UTF-8");
      }
      return result;
    }

    NSColor* color(Color c) {
      return [NSColor colorWithSRGBRed:c.red / 255.0
                                 green:c.green / 255.0
                                  blue:c.blue / 255.0
                                 alpha:c.alpha / 255.0];
    }

    View& record(int id) {
      auto found = views.find(id);
      if (found == views.end()) {
        throw std::logic_error("Unknown AppKit widget handle");
      }
      return *found->second;
    }

    bool panel(Type type) {
      return type == Type::Panel || type == Type::Toolbar;
    }

    bool toggle(Type type) {
      return type == Type::CheckBox || type == Type::RadioButton || type == Type::Switch;
    }

    bool effective(const View& v) {
      if (!v.visible || !v.enabled) {
        return false;
      }
      for (int p = v.parent; p; p = record(p).parent) {
        if (!record(p).visible || !record(p).enabled) {
          return false;
        }
      }
      return true;
    }

    NSView* accessibilityView(View& v) {
      return v.control ? (NSView*)v.control : v.content;
    }

    void accessibility(View& v) {
      const auto& text =
        v.accessible.empty() ? (v.type == Type::Image ? v.alt : v.text) : v.accessible;
      [accessibilityView(v) setAccessibilityLabel:text.empty() ? nil : stringValue(text)];
    }

    void refreshHost() {
      NSView* view = host;
      if (!view) {
        return;
      }
      auto brush = sceneRoot
        ? ios_detail::backgroundPaint(record(sceneRoot).style, true, record(sceneRoot).visible)
            .scene
        : std::nullopt;
      // Explicit scene color covers the window content without changing the
      // native title bar/toolbar materials or respecting a fixed aspect ratio.
      if (brush) {
        view.wantsLayer = YES;
        view.layer.backgroundColor = color(*brush).CGColor;
      } else {
        if (view.layer) {
          view.layer.backgroundColor =
            originalHostBackground ? originalHostBackground.CGColor : nullptr;
        }
        view.wantsLayer = originalHostLayer;
      }
    }

    void projectEnabled() {
      for (auto& [id, v] : views) {
        if (v->control) {
          v->control.enabled = effective(*v);
        }
      }
    }

    void removeArranged(View& v) {
      if ([v.container.superview isKindOfClass:NSStackView.class]) {
        [(NSStackView*)v.container.superview removeArrangedSubview:v.container];
      }
      [v.container removeFromSuperview];
    }

    void arrange(int id) {
      auto& v = record(id);
      if (!v.parent) {
        return;
      }
      auto& p = record(v.parent);
      NSStackView* stack = (NSStackView*)p.content;
      NSUInteger index = 0;
      for (int child : p.children) {
        if (child == id) {
          break;
        }
        if (record(child).visible) {
          ++index;
        }
      }
      if (!v.visible) {
        removeArranged(v);
        return;
      }
      if (v.container.superview == stack &&
        [stack.arrangedSubviews indexOfObjectIdenticalTo:v.container] == index) {
        return;
      }
      removeArranged(v);
      [stack insertArrangedSubview:v.container atIndex:index];
    }

    void detach(int id, View& v) {
      if (v.parent) {
        auto& siblings = record(v.parent).children;
        std::erase(siblings, id);
      }
      if (v.rootConstraints) {
        [NSLayoutConstraint deactivateConstraints:v.rootConstraints];
        v.rootConstraints = nil;
      }
      removeArranged(v);
      v.parent = 0;
      if (sceneRoot == id) {
        sceneRoot = 0;
        refreshHost();
      }
    }

    void disconnect(View& v) {
      if (v.action) {
        v.action.invoke = nil;
        v.control.target = nil;
      }
      if (v.type == Type::Slider) {
        ((LBMacSlider*)v.control).begin = nil;
        ((LBMacSlider*)v.control).commit = nil;
      }
    }

    void reset() {
      // Retire handles and callbacks together; parent records remain valid
      // through all detach operations during exceptional teardown.
      for (auto& [id, v] : views) {
        disconnect(*v);
      }
      for (auto& [id, v] : views) {
        detach(id, *v);
      }
      views.clear();
      sceneRoot = 0;
      refreshHost();
      if (styles) {
        styles->reset();
      }
      [errorView removeFromSuperview];
      errorView = nil;
    }

    NSFont* styledFont(NSFont* original, const BasicCssStyle& style) {
      if (!original) {
        original = [NSFont systemFontOfSize:NSFont.systemFontSize];
      }
      if (!style.fontSize && !style.family && !style.bold && !style.italic) {
        return original;
      }
      const auto size = style.fontSize.value_or(original.pointSize);
      NSFont* font =
        [NSFont fontWithName:original.fontName size:size] ?: [NSFont systemFontOfSize:size];
      if (style.family) {
        auto family = *style.family;
        if (family.size() >= 2 && (family.front() == '"' || family.front() == '\'')
          && family.front() == family.back()) {
          family = family.substr(1, family.size() - 2);
        }
        if (family == "system" || family == "system-ui") {
          font = [NSFont systemFontOfSize:size];
        } else if (NSFont* requested = [NSFont fontWithName:stringValue(family) size:size]) {
          font = requested;
        } else {
          styles->warn("AppKit CSS font not available: " + family);
        }
      }
      auto* manager = NSFontManager.sharedFontManager;
      if (style.bold) {
        font = *style.bold ? [manager convertFont:font toHaveTrait:NSBoldFontMask]
                           : [manager convertFont:font toNotHaveTrait:NSBoldFontMask];
      }
      if (style.italic) {
        font = *style.italic ? [manager convertFont:font toHaveTrait:NSItalicFontMask]
                             : [manager convertFont:font toNotHaveTrait:NSItalicFontMask];
      }
      return font ?: original;
    }

    void applyAppearance(int id, View& v) {
      const auto& s = v.style;
      auto paint = ios_detail::backgroundPaint(s, sceneRoot == id, v.visible);
      const bool customFrame =
        !v.border.mixedSides && std::ranges::any_of(s.frame.sides, [](const auto& line) {
          return line.width || line.style || line.color || line.currentColor;
        });
      const bool customRadius =
        !v.border.mixedCorners && std::ranges::any_of(s.frame.corners, [](const auto& r) {
          return r.has_value();
        });
      // Do not install a custom layer on unstyled native controls; the OS
      // owns their materials, animation, tint and control sizing.
      const bool surface = paint.surface || customFrame || customRadius;
      if (surface) {
        v.surface.wantsLayer = YES;
      }
      if (v.surface.layer) {
        v.surface.layer.backgroundColor = paint.surface ? color(*paint.surface).CGColor : nullptr;
        v.surface.layer.borderWidth = v.border.width;
        v.surface.layer.borderColor =
          v.border.color ? color(*v.border.color).CGColor : NSColor.labelColor.CGColor;
        v.surface.layer.cornerRadius = v.border.radius;
      }
      if (!surface) {
        v.surface.wantsLayer = NO;
      }
      if (sceneRoot == id) {
        refreshHost();
      }
      if (panel(v.type)) {
        ((NSStackView*)v.content).spacing = s.gap.value_or(v.spacing);
      }
      NSColor* foreground = s.foreground ? color(*s.foreground) : nil;
      if (v.caption) {
        v.caption.font = styledFont(v.defaultFont, s);
        v.caption.textColor = foreground ?: v.defaultText;
      }
      if (v.type == Type::Button || v.type == Type::CheckBox || v.type == Type::RadioButton) {
        NSButton* button = (NSButton*)v.control;
        NSFont* font = styledFont(v.defaultFont, s);
        button.font = font;
        // Replacing a push-button bezel is opt-in. The check/radio glyphs
        // remain native even when their enclosing surface has a CSS color.
        if (v.type == Type::Button) {
          button.bordered =
            v.defaultBordered && !(paint.suppressNative || customFrame || customRadius);
          button.bezelStyle = v.defaultBezel;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
          // A toolbar is the appropriate control layer for native Glass.
          // Older OS/SDK combinations keep the ordinary native bezel.
          if (@available(macOS 26.0, *)) {
            if (button.bordered && v.parent && record(v.parent).type == Type::Toolbar) {
              button.bezelStyle = NSBezelStyleGlass;
            }
          }
#endif
        }
        NSString* title = stringValue(v.text);
        if (foreground) {
          NSMutableDictionary* attributes = [NSMutableDictionary dictionary];
          attributes[NSForegroundColorAttributeName] = foreground;
          if (font) {
            attributes[NSFontAttributeName] = font;
          }
          button.attributedTitle = [[NSAttributedString alloc] initWithString:title
                                                                   attributes:attributes];
        } else {
          button.title = title;
        }
      } else if (v.type == Type::Slider) {
        ((NSSlider*)v.control).trackFillColor = foreground ?: v.defaultTrack;
      }
      // NSProgressIndicator controls its own native bar tint.
    }

    void layout(View& v) {
      if (v.constraints) {
        [NSLayoutConstraint deactivateConstraints:v.constraints];
      }
      NSMutableArray<NSLayoutConstraint*>* c = [NSMutableArray array];
      auto add = [&](NSLayoutConstraint* constraint,
                   NSLayoutPriority priority = NSLayoutPriorityRequired) {
        constraint.priority = priority;
        [c addObject:constraint];
      };
      const auto margin = v.style.margin.value_or(v.box.margin);
      const auto padding = v.style.padding.value_or(Insets{});
      const auto border = v.border.width;
      auto* wrap = v.container;
      auto* surface = v.surface;
      auto* content = v.content;
      const bool vertical = !v.parent || record(v.parent).orientation == Orientation::Vertical;
      constexpr NSLayoutPriority preferred = 999;
      // The wrapper participates in the stack. Cross-axis alignment is local
      // to the child; the main-axis edges describe its margin box.
      if (vertical) {
        add([surface.topAnchor constraintEqualToAnchor:wrap.topAnchor constant:-margin.top],
          preferred);
        if (v.rootConstraints && !v.box.expand) {
          // The window fills the viewport, but unexpanded content keeps its
          // intrinsic height instead of stretching every native control.
          add([surface.bottomAnchor constraintGreaterThanOrEqualToAnchor:wrap.bottomAnchor
                                                                constant:margin.bottom],
            preferred);
          add([surface.bottomAnchor constraintEqualToAnchor:wrap.bottomAnchor
                                                   constant:margin.bottom],
            1);
        } else {
          add([surface.bottomAnchor constraintEqualToAnchor:wrap.bottomAnchor
                                                   constant:margin.bottom],
            preferred);
        }
        add([surface.leadingAnchor constraintGreaterThanOrEqualToAnchor:wrap.leadingAnchor
                                                               constant:margin.left],
          preferred);
        add([surface.trailingAnchor constraintLessThanOrEqualToAnchor:wrap.trailingAnchor
                                                             constant:-margin.right],
          preferred);
        if (v.box.align == Align::Center) {
          add([surface.centerXAnchor constraintEqualToAnchor:wrap.centerXAnchor
                                                    constant:(margin.left - margin.right) / 2]);
        } else if (v.box.align == Align::End) {
          add([surface.trailingAnchor constraintEqualToAnchor:wrap.trailingAnchor
                                                     constant:-margin.right],
            preferred);
        } else {
          add([surface.leadingAnchor constraintEqualToAnchor:wrap.leadingAnchor
                                                    constant:margin.left],
            preferred);
          if (v.box.align == Align::Stretch) {
            add([surface.trailingAnchor constraintEqualToAnchor:wrap.trailingAnchor
                                                       constant:-margin.right],
              NSLayoutPriorityDefaultHigh);
          }
        }
      } else {
        add([surface.leadingAnchor constraintEqualToAnchor:wrap.leadingAnchor constant:margin.left],
          preferred);
        add([surface.trailingAnchor constraintEqualToAnchor:wrap.trailingAnchor
                                                   constant:-margin.right],
          preferred);
        add([surface.topAnchor constraintLessThanOrEqualToAnchor:wrap.topAnchor
                                                        constant:-margin.top],
          preferred);
        add([surface.bottomAnchor constraintGreaterThanOrEqualToAnchor:wrap.bottomAnchor
                                                              constant:margin.bottom],
          preferred);
        if (v.box.align == Align::Center) {
          add([surface.centerYAnchor constraintEqualToAnchor:wrap.centerYAnchor
                                                    constant:(margin.bottom - margin.top) / 2]);
        } else if (v.box.align == Align::End) {
          add([surface.bottomAnchor constraintEqualToAnchor:wrap.bottomAnchor
                                                   constant:margin.bottom],
            preferred);
        } else {
          add([surface.topAnchor constraintEqualToAnchor:wrap.topAnchor constant:-margin.top],
            preferred);
          if (v.box.align == Align::Stretch) {
            add([surface.bottomAnchor constraintEqualToAnchor:wrap.bottomAnchor
                                                     constant:margin.bottom],
              NSLayoutPriorityDefaultHigh);
          }
        }
      }
      add([content.leadingAnchor constraintEqualToAnchor:surface.leadingAnchor
                                                constant:padding.left + border],
        preferred);
      add([content.trailingAnchor constraintEqualToAnchor:surface.trailingAnchor
                                                 constant:-padding.right - border],
        preferred);
      add([content.topAnchor constraintEqualToAnchor:surface.topAnchor
                                            constant:-padding.top - border],
        preferred);
      add([content.bottomAnchor constraintEqualToAnchor:surface.bottomAnchor
                                               constant:padding.bottom + border],
        preferred);
      auto size = [&](NSLayoutDimension* d, float min, float max, std::optional<float> css) {
        if (css) {
          add([d constraintEqualToConstant:*css], preferred);
        } else {
          if (min > 0) {
            add([d constraintGreaterThanOrEqualToConstant:min], preferred);
          }
          if (std::isfinite(max)) {
            add([d constraintLessThanOrEqualToConstant:max], preferred);
          }
        }
      };
      size(surface.widthAnchor, v.box.limits.min.width, v.box.limits.max.width, v.style.width);
      size(surface.heightAnchor, v.box.limits.min.height, v.box.limits.max.height, v.style.height);
      if (v.type == Type::Element) {
        add([content.widthAnchor constraintEqualToConstant:0], 1);
        add([content.heightAnchor constraintEqualToConstant:0], 1);
      }
      if (v.type == Type::Separator) {
        auto* d =
          v.orientation == Orientation::Horizontal ? surface.heightAnchor : surface.widthAnchor;
        add([d constraintEqualToConstant:1], NSLayoutPriorityDefaultHigh);
      }
      if (v.type == Type::Slider || v.type == Type::ProgressBar) {
        add([surface.widthAnchor constraintGreaterThanOrEqualToConstant:100],
          NSLayoutPriorityDefaultLow);
      }
      // Stretch the wrapper across the available stack width/height, then
      // let its local Box alignment and authored dimensions constrain content.
      if (v.parent && wrap.superview == record(v.parent).content) {
        auto* stack = record(v.parent).content;
        if (vertical) {
          add([wrap.widthAnchor constraintEqualToAnchor:stack.widthAnchor],
            NSLayoutPriorityDefaultHigh);
        } else {
          add([wrap.heightAnchor constraintEqualToAnchor:stack.heightAnchor],
            NSLayoutPriorityDefaultHigh);
        }
      }
      const auto axis =
        vertical ? NSLayoutConstraintOrientationVertical : NSLayoutConstraintOrientationHorizontal;
      const auto hugging =
        v.box.expand ? NSLayoutPriorityDefaultLow - 1 : NSLayoutPriorityDefaultHigh;
      [content setContentHuggingPriority:hugging forOrientation:axis];
      if (panel(v.type)) {
        [(NSStackView*)content setHuggingPriority:hugging forOrientation:axis];
      }
      v.constraints = c;
      [NSLayoutConstraint activateConstraints:c];
    }

    void refreshStyles(int subtree = 0) {
      for (auto& [id, v] : views) {
        if (subtree) {
          int p = id;
          while (p && p != subtree) {
            p = record(p).parent;
          }
          if (!p) {
            continue;
          }
        }
        auto next = styles->resolve(id);
        if (next == v->style) {
          continue;
        }
        v->style = std::move(next);
        v->border = ios_detail::uniformBorder(v->style);
        if (v->border.mixedSides) {
          styles->warn("AppKit CSS skips mixed-side or non-solid borders");
        }
        if (v->border.mixedCorners) {
          styles->warn("AppKit CSS skips mixed corner radii");
        }
        if (v->border.outline) {
          styles->warn("AppKit CSS skips outlines");
        }
        applyAppearance(id, *v);
        layout(*v);
      }
    }

    void place(int id, int parent, std::size_t index) {
      auto& v = record(id);
      if (parent) {
        auto& p = record(parent);
        if (!panel(p.type)) {
          throw std::logic_error("Expected an AppKit panel parent");
        }
        if (v.parent == parent) {
          auto found = std::ranges::find(p.children, id);
          if (found != p.children.end() && std::size_t(found - p.children.begin()) == index) {
            return;
          }
        }
        detach(id, v);
        if (index > p.children.size()) {
          throw std::logic_error("Invalid AppKit child index");
        }
        p.children.insert(p.children.begin() + index, id);
        v.parent = parent;
        arrange(id);
      } else {
        if (sceneRoot == id) {
          return;
        }
        NSView* view = host;
        if (!view) {
          throw std::logic_error("AppKit host not connected");
        }
        detach(id, v);
        [view addSubview:v.container];
        sceneRoot = id;
        auto* safe = view.safeAreaLayoutGuide;
        v.rootConstraints = @[
          [v.container.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
          [v.container.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
          [v.container.topAnchor constraintEqualToAnchor:safe.topAnchor],
          [v.container.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor]
        ];
        [NSLayoutConstraint activateConstraints:v.rootConstraints];
      }
      if (styles->place(id, parent)) {
        refreshStyles(id);
      }
      // Placement also determines the system toolbar bezel; sync even when CSS is equal.
      applyAppearance(id, v);
      layout(v);
      projectEnabled();
    }

    void projectToggle(View& v) {
      if (v.type == Type::Switch) {
        ((NSSwitch*)v.control).state = v.checked ? NSControlStateValueOn : NSControlStateValueOff;
      } else {
        ((NSButton*)v.control).state = v.checked ? NSControlStateValueOn : NSControlStateValueOff;
      }
    }

    void projectRange(View& v) {
      const double fraction = ios_detail::fraction(v.range, v.value);
      if (v.type == Type::Slider) {
        ((NSSlider*)v.control).doubleValue = fraction;
      } else {
        ((NSProgressIndicator*)v.content).doubleValue = fraction;
      }
    }

    void sliderEvent(int id, bool commit) {
      auto found = views.find(id);
      if (found == views.end() || !effective(*found->second)) {
        return;
      }
      auto& v = *found->second;
      auto event = v.gesture.event(v.range,
        v.value,
        static_cast<float>(((NSSlider*)v.control).doubleValue),
        commit);
      if (event) {
        handleEvent(id, event->code, event->value);
        declarative::update();
      }
      if (auto current = views.find(id); current != views.end()) {
        projectRange(*current->second);
      }
    }

    void activate(int id) {
      auto found = views.find(id);
      if (found == views.end()) {
        return;
      }
      auto& v = *found->second;
      if (v.type == Type::Slider) {
        sliderEvent(id, !((LBMacSlider*)v.control).trackingPointer);
        return;
      }
      if (effective(v)) {
        handleEvent(id, 0, 0);
        declarative::update();
      }
      if (auto current = views.find(id); current != views.end() && toggle(current->second->type)) {
        projectToggle(*current->second);
      }
    }

    NSString* imagePath(const std::string& uri) {
      NSString* relative = assets[stringValue(uri)];
      return relative ? [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:relative]
                      : nil;
    }

    void report(std::string_view message) {
      reset();
      NSView* view = host;
      if (!view) {
        return;
      }
      errorView = [NSTextField wrappingLabelWithString:stringValue(message)];
      errorView.translatesAutoresizingMaskIntoConstraints = NO;
      [view addSubview:errorView];
      [NSLayoutConstraint activateConstraints:@[
        [errorView.leadingAnchor constraintEqualToAnchor:view.leadingAnchor constant:16],
        [errorView.trailingAnchor constraintEqualToAnchor:view.trailingAnchor constant:-16],
        [errorView.topAnchor constraintEqualToAnchor:view.topAnchor constant:-16]
      ]];
      NSLog(@"Ladybyte: %@", errorView.stringValue);
    }
  }  // namespace

  int createWidget(Type type) {
    mainThread();
    if (!host || !styles) {
      throw std::logic_error("AppKit host not connected");
    }
    if (!appkit_detail::supports(type)) {
      throw std::invalid_argument("Widget not yet implemented on AppKit; use --backend sdl");
    }
    if (serial == std::numeric_limits<int>::max()) {
      throw std::overflow_error("AppKit widget handle limit");
    }
    const int id = ++serial;
    auto v = std::make_unique<View>();
    v->type = type;
    v->container = [[NSView alloc] init];
    v->surface = [[NSView alloc] init];
    if (panel(type)) {
      NSStackView* stack = [[NSStackView alloc] init];
      v->orientation = type == Type::Toolbar ? Orientation::Horizontal : Orientation::Vertical;
      stack.orientation = type == Type::Toolbar ? NSUserInterfaceLayoutOrientationHorizontal
                                                : NSUserInterfaceLayoutOrientationVertical;
      stack.alignment = type == Type::Toolbar ? NSLayoutAttributeCenterY : NSLayoutAttributeLeading;
      stack.distribution = NSStackViewDistributionFill;
      // Hidden children remain in our logical order, not in AppKit's stack.
      stack.detachesHiddenViews = NO;
      v->content = stack;
    } else if (type == Type::Label) {
      v->caption = [NSTextField wrappingLabelWithString:@""];
      v->content = v->caption;
      v->defaultFont = v->caption.font;
      v->defaultText = v->caption.textColor;
    } else if (type == Type::Button || type == Type::CheckBox || type == Type::RadioButton) {
      // Leave system bezel/material defaults alone, allowing the linked
      // macOS SDK and current system appearance to choose native styling.
      NSButton* button = type == Type::CheckBox
        ? [NSButton checkboxWithTitle:@"" target:nil action:nullptr]
        : type == Type::RadioButton ? [NSButton radioButtonWithTitle:@"" target:nil action:nullptr]
                                    : [NSButton buttonWithTitle:@"" target:nil action:nullptr];
      v->control = button;
      v->content = button;
      v->defaultFont = button.font;
      v->defaultBordered = button.bordered;
      v->defaultBezel = button.bezelStyle;
    } else if (type == Type::Switch) {
      NSSwitch* control = [[NSSwitch alloc] init];
      v->control = control;
      v->caption = [NSTextField labelWithString:@""];
      v->defaultFont = v->caption.font;
      v->defaultText = v->caption.textColor;
      NSStackView* stack = [NSStackView stackViewWithViews:@[v->caption, control]];
      stack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
      stack.alignment = NSLayoutAttributeCenterY;
      stack.spacing = 6;
      v->content = stack;
    } else if (type == Type::Slider) {
      LBMacSlider* slider = [[LBMacSlider alloc] init];
      slider.minValue = 0;
      slider.maxValue = 1;
      slider.continuous = YES;
      slider.begin = ^{
        if (auto f = views.find(id); f != views.end()) {
          f->second->gesture.reset();
        }
      };
      slider.commit = ^{
        sliderEvent(id, true);
      };
      v->control = slider;
      v->content = slider;
      v->defaultTrack = slider.trackFillColor;
    } else if (type == Type::ProgressBar) {
      NSProgressIndicator* progress = [[NSProgressIndicator alloc] init];
      progress.style = NSProgressIndicatorStyleBar;
      progress.indeterminate = NO;
      progress.minValue = 0;
      progress.maxValue = 1;
      progress.doubleValue = 0;
      v->content = progress;
    } else if (type == Type::Separator) {
      NSBox* separator = [[NSBox alloc] init];
      separator.boxType = NSBoxSeparator;
      v->content = separator;
    } else if (type == Type::Image) {
      LBMacImage* image = [[LBMacImage alloc] init];
      image.imageScaling = NSImageScaleProportionallyUpOrDown;
      v->content = image;
    } else {
      v->content = [[NSView alloc] init];
    }
    if (v->control) {
      v->action = [[LBMacAction alloc] init];
      v->action.invoke = ^{
        activate(id);
      };
      v->control.target = v->action;
      v->control.action = @selector(activate:);
    }
    v->container.translatesAutoresizingMaskIntoConstraints = NO;
    v->surface.translatesAutoresizingMaskIntoConstraints = NO;
    v->content.translatesAutoresizingMaskIntoConstraints = NO;
    [v->container addSubview:v->surface];
    [v->surface addSubview:v->content];
    auto& result = *v;
    views.emplace(id, std::move(v));
    styles->add(id, type);
    try {
      layout(result);
      refreshStyles(id);
    } catch (...) {
      removeWidget(id);
      throw;
    }
    return id;
  }

  void removeWidget(int id) noexcept {
    try {
      mainThread();
      auto found = views.find(id);
      if (found == views.end()) {
        return;
      }
      disconnect(*found->second);
      detach(id, *found->second);
      views.erase(found);
      if (styles) {
        styles->remove(id);
      }
    } catch (...) {
    }
  }

  bool interactive(int id) {
    mainThread();
    auto f = views.find(id);
    return f != views.end() && effective(*f->second);
  }

  bool hasImage(const std::string& uri) {
    mainThread();
    NSString* path = imagePath(uri);
    return path && [NSFileManager.defaultManager fileExistsAtPath:path];
  }

  bool selectOpen(int) {
    throw std::logic_error("AppKit dropdowns are not yet implemented");
  }

  std::string readText(int) {
    throw std::logic_error("AppKit text editors are not yet implemented");
  }

  std::size_t countGraphemes(std::string_view value) {
    mainThread();
    NSString* string = stringValue(value);
    __block std::size_t result = 0;
    [string enumerateSubstringsInRange:NSMakeRange(0, string.length)
                               options:NSStringEnumerationByComposedCharacterSequences
      | NSStringEnumerationSubstringNotRequired
                            usingBlock:^(NSString*, NSRange, NSRange, BOOL*) {
                              ++result;
                            }];
    return result;
  }

  void apply(int id, const char* operation, const std::string& data, double number) {
    mainThread();
    std::string_view op(operation);
    if (op == "validateCss") {
      if (styles) {
        styles->validateInline(data);
      } else {
        ios_detail::StyleTree validation({}, {}, {});
        validation.validateInline(data);
      }
      return;
    }
    if (!id) {
      if (op == "reset") {
        reset();
      } else if (op == "start") {
        if (!host) {
          throw std::logic_error("AppKit host not connected");
        }
      } else if (op == "error") {
        report(data);
      } else {
        throw std::logic_error("Unknown AppKit root operation");
      }
      return;
    }
    auto& v = record(id);
    if (op == "place") {
      if (!std::isfinite(number) || number < 0 || std::trunc(number) != number) {
        throw std::invalid_argument("Invalid AppKit placement");
      }
      place(id, std::stoi(data), static_cast<std::size_t>(number));
      return;
    }
    if (op == "css") {
      if (styles->inlineStyle(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "classes") {
      if (styles->classes(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "boundary") {
      if (styles->boundary(id, number != 0)) {
        refreshStyles(id);
      }
    } else if (op == "scope") {
      if (styles->scoped(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "global") {
      if (styles->global(data)) {
        refreshStyles();
      }
    } else if (op == "finishScope") {
    } else if (op == "id") {
      [accessibilityView(v) setAccessibilityIdentifier:stringValue(data)];
      if (styles->identity(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "name") {
      v.accessible = data;
      accessibility(v);
    } else if (op == "text") {
      v.text = data;
      if (v.caption) {
        v.caption.stringValue = stringValue(data);
        if (v.type == Type::Switch) {
          v.caption.hidden = data.empty();
        }
      }
      applyAppearance(id, v);
      accessibility(v);
    } else if (op == "checked" && toggle(v.type)) {
      v.checked = number != 0;
      projectToggle(v);
    } else if (op == "visible") {
      if (v.visible != (number != 0)) {
        v.visible = number != 0;
        v.container.hidden = !v.visible;
        arrange(id);
        layout(v);
        if (sceneRoot == id) {
          refreshHost();
        }
        projectEnabled();
      }
    } else if (op == "enabled") {
      v.enabled = number != 0;
      projectEnabled();
    } else if (op == "source" && v.type == Type::Image) {
      if (v.source == data) {
        return;
      }
      NSImage* image =
        data.empty() ? nil : [[NSImage alloc] initWithContentsOfFile:imagePath(data)];
      if (!data.empty() && !image) {
        throw std::invalid_argument("Unable to decode image " + data);
      }
      ((NSImageView*)v.content).image = image;
      v.source = data;
    } else if (op == "alt" && v.type == Type::Image) {
      v.alt = data;
      accessibility(v);
    } else if (op == "imageFit" && v.type == Type::Image) {
      auto* image = (LBMacImage*)v.content;
      image.cover = static_cast<ImageFit>(static_cast<int>(number)) == ImageFit::Cover;
      switch (static_cast<ImageFit>(static_cast<int>(number))) {
        case ImageFit::Natural:
          image.imageScaling = NSImageScaleNone;
          break;
        case ImageFit::Stretch:
          image.imageScaling = NSImageScaleAxesIndependently;
          break;
        case ImageFit::Contain:
        case ImageFit::Cover:
          image.imageScaling = NSImageScaleProportionallyUpOrDown;
          break;
      }
      [image setNeedsDisplay:YES];
    } else if (op == "orientation" && panel(v.type)) {
      auto direction = static_cast<Orientation>(static_cast<int>(number));
      if (direction == v.orientation) {
        return;
      }
      v.orientation = direction;
      auto* stack = (NSStackView*)v.content;
      stack.orientation = direction == Orientation::Vertical
        ? NSUserInterfaceLayoutOrientationVertical
        : NSUserInterfaceLayoutOrientationHorizontal;
      stack.alignment =
        direction == Orientation::Vertical ? NSLayoutAttributeLeading : NSLayoutAttributeCenterY;
      for (int child : v.children) {
        layout(record(child));
      }
    } else if (op == "spacing" && panel(v.type)) {
      v.spacing = static_cast<float>(number);
      ((NSStackView*)v.content).spacing = v.style.gap.value_or(v.spacing);
    } else if (op == "separatorAxis" && v.type == Type::Separator) {
      v.orientation = static_cast<Orientation>(static_cast<int>(number));
      layout(v);
    } else if ((v.type == Type::Slider || v.type == Type::ProgressBar)
      && (op == "min" || op == "max" || op == "step" || op == "value")) {
      if (op == "min") {
        v.range.minimum = number;
      } else if (op == "max") {
        v.range.maximum = number;
      } else if (op == "step") {
        v.range.step = number;
      } else {
        v.value = number;
        projectRange(v);
      }
    } else {
      auto previous = v.box;
      if (op == "expand") {
        v.box.expand = number != 0;
      } else if (op == "align") {
        v.box.align = static_cast<Align>(static_cast<int>(number));
      } else if (op == "minWidth") {
        v.box.limits.min.width = static_cast<float>(number);
      } else if (op == "minHeight") {
        v.box.limits.min.height = static_cast<float>(number);
      } else if (op == "maxWidth") {
        v.box.limits.max.width = static_cast<float>(number);
      } else if (op == "maxHeight") {
        v.box.limits.max.height = static_cast<float>(number);
      } else if (op == "marginTop") {
        v.box.margin.top = static_cast<float>(number);
      } else if (op == "marginRight") {
        v.box.margin.right = static_cast<float>(number);
      } else if (op == "marginBottom") {
        v.box.margin.bottom = static_cast<float>(number);
      } else if (op == "marginLeft") {
        v.box.margin.left = static_cast<float>(number);
      } else {
        throw std::logic_error("Unsupported AppKit operation: " + std::string(op));
      }
      if (previous != v.box) {
        layout(v);
      }
    }
  }
}  // namespace ladybyte::ui::portable_detail

namespace ladybyte::ui::appkit_detail {
  void bindHost(NSView* view, NSDictionary* paths, NSArray<NSString*>* globals) {
    using namespace portable_detail;
    mainThread();
    if (!view || host) {
      throw std::logic_error("AppKit supports one active window");
    }
    std::vector<std::string> uris;
    for (NSString* uri in globals) {
      NSData* bytes = [uri dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
      if (!bytes || !bytes.length) {
        throw std::invalid_argument("Invalid global stylesheet URI");
      }
      uris.emplace_back(static_cast<const char*>(bytes.bytes), bytes.length);
    }
    auto next = std::make_unique<ios_detail::StyleTree>(
      [paths](const std::string& uri) {
        NSString* relative = paths[stringValue(uri)];
        if (![relative hasSuffix:@".css"]) {
          throw std::invalid_argument("Unknown stylesheet " + uri);
        }
        NSData* bytes = [NSData dataWithContentsOfFile:[NSBundle.mainBundle.resourcePath
                                                         stringByAppendingPathComponent:relative]];
        if (!bytes) {
          throw std::invalid_argument("Unable to read stylesheet " + uri);
        }
        if (!bytes.length) {
          return std::string{};
        }
        return std::string(static_cast<const char*>(bytes.bytes), bytes.length);
      },
      [](const std::string& warning) {
        NSLog(@"Ladybyte: %@", stringValue(warning));
      },
      uris);
    host = view;
    originalHostLayer = view.wantsLayer;
    originalHostBackground =
      view.layer.backgroundColor ? [NSColor colorWithCGColor:view.layer.backgroundColor] : nil;
    assets = paths;
    styles = std::move(next);
  }

  void releaseHost() noexcept {
    using namespace portable_detail;
    try {
      mainThread();
      reset();
      styles.reset();
      assets = nil;
      host = nil;
      originalHostBackground = nil;
    } catch (...) {
    }
  }

  void showError(const char* message) {
    portable_detail::report(message ? message : "Unknown Ladybyte error");
  }
}  // namespace ladybyte::ui::appkit_detail
