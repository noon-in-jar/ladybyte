#import "uikit_host.h"
#import "uikit_editor.h"
#import "uikit_numeric.h"
#import "uikit_dropdown.h"
#include "../ui/portable/bridge.h"
#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui/image_model.h>

#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace ladybyte::ui::portable_detail {
  namespace {
    struct View {
        UIView* container;
        UIView* content;
        UIControl* control = nil;
        LBUIKitEditor* editor = nil;
        LBUIKitNumber* numeric = nil;
        LBUIKitDropdown* dropdown = nil;
        UILabel* switchLabel = nil;
        NSArray<NSLayoutConstraint*>* constraints;
        NSArray<NSLayoutConstraint*>* rootConstraints;
        Type type;
        int parent{};
        bool enabled = true, visible = true, checked = false;
        Box box;
        Orientation orientation = Orientation::Vertical;
        std::string source, alt, accessible, text, placeholder;
    };

    // The existing application is a single-scene host. UIKit does not own
    // the C++ widget tree; it owns only the native projections of its handles.
    __weak UIView* host;
    NSDictionary* assets;
    UILabel* errorView;
    std::map<int, std::unique_ptr<View>> views;
    int serial = 0;

    void mainThread() {
      if (![NSThread isMainThread]) throw std::logic_error("UIKit UI requires the main thread");
    }

    NSString* stringValue(std::string_view value) {
      if (value.contains('\0')) throw std::invalid_argument("Invalid UIKit string");
      NSString* result = [[NSString alloc] initWithBytes:value.data()
        length:value.size() encoding:NSUTF8StringEncoding];
      if (!result) throw std::invalid_argument("Invalid UIKit UTF-8");
      return result;
    }

    View& record(int id) {
      auto found = views.find(id);
      if (found == views.end()) throw std::logic_error("Unknown UIKit widget handle");
      return *found->second;
    }

    bool isPanel(Type type) {
      return type == Type::Panel || type == Type::Toolbar;
    }

    bool isToggleButton(Type type) {
      return type == Type::CheckBox || type == Type::RadioButton;
    }

    UIView* accessibilityView(View& v) {
      if (v.editor) return v.editor.controlView;
      if (v.numeric) return v.numeric.controlView;
      if (v.dropdown) return v.dropdown.view;
      return v.control ? v.control : v.content;
    }

    void detach(View& v) {
      [v.dropdown close];
      if (v.rootConstraints) {
        [NSLayoutConstraint deactivateConstraints:v.rootConstraints];
        v.rootConstraints = nil;
      }
      if ([v.container.superview isKindOfClass:UIStackView.class])
        [(UIStackView*)v.container.superview removeArrangedSubview:v.container];
      [v.container removeFromSuperview];
      v.parent = 0;
    }

    void reset() {
      for (auto& [id, v] : views) {
        [v->editor disconnect];
        [v->numeric disconnect];
        [v->dropdown disconnect];
        detach(*v);
      }
      views.clear();
      [errorView removeFromSuperview];
      errorView = nil;
    }

    bool enabled(const View& v) {
      if (!v.enabled) return false;
      auto parent = v.parent;
      while (parent) {
        const auto& p = record(parent);
        if (!p.enabled) return false;
        parent = p.parent;
      }
      return true;
    }

    bool visible(const View& v) {
      if (!v.visible) return false;
      auto parent = v.parent;
      while (parent) {
        const auto& p = record(parent);
        if (!p.visible) return false;
        parent = p.parent;
      }
      return true;
    }

    void updateEnabled() {
      for (auto& [id, v] : views) {
        const bool active = enabled(*v);
        v->container.userInteractionEnabled = active && v->type != Type::Separator && v->type != Type::ProgressBar;
        if (v->control) v->control.enabled = active;
        if (v->editor) [v->editor setEnabled:active && visible(*v)];
        if (v->numeric) [v->numeric setEnabled:active && visible(*v)];
        if (v->dropdown) [v->dropdown setEnabled:active && visible(*v)];
      }
    }

    void updateAccessibility(View& v) {
      const auto& fallback = v.editor ? v.placeholder : (v.type == Type::Switch || v.numeric || v.dropdown ? v.text : v.alt);
      const auto& name = v.accessible.empty() ? fallback : v.accessible;
      accessibilityView(v).accessibilityLabel = name.empty()
        ? (v.type == Type::SpinBox ? @"Value" : (v.dropdown ? @"Select" : nil)) : stringValue(name);
      if (v.type == Type::Image)
        v.content.isAccessibilityElement = !name.empty();
    }

    void updateToggle(View& v) {
      if (v.type == Type::Switch) {
        // UIKit's programmatic setter does not send valueChanged.
        [(UISwitch*)v.control setOn:v.checked animated:NO];
      } else {
        UIButton* button = (UIButton*)v.control;
        NSString* symbol = v.type == Type::CheckBox
          ? (v.checked ? @"checkmark.square.fill" : @"square")
          : (v.checked ? @"largecircle.fill.circle" : @"circle");
        UIButtonConfiguration* configuration = button.configuration;
        configuration.image = [UIImage systemImageNamed:symbol];
        button.configuration = configuration;
        auto traits = button.accessibilityTraits;
        if (v.checked) traits |= UIAccessibilityTraitSelected;
        else traits &= ~UIAccessibilityTraitSelected;
        button.accessibilityTraits = traits;
      }
    }

    void activateSwitch(int handle) {
      auto found = views.find(handle);
      if (found == views.end()) return;
      auto& v = *found->second;
      UISwitch* control = (UISwitch*)v.control;
      // The C++ model owns the value. Only a genuine changed native
      // value activates it; stale or blocked actions restore its projection.
      if (enabled(v) && visible(v) && bool(control.on) != v.checked) {
        handleEvent(handle, 0, 0);
        declarative::update();
      }
      // A callback may replace the root, so do not retain a View reference.
      found = views.find(handle);
      if (found != views.end()) updateToggle(*found->second);
    }

    // One wrapper per widget lets a stack arrange margins independently of
    // the widget's content. Cross-axis alignment stays local to the child.
    void layout(View& v) {
      if (v.constraints) [NSLayoutConstraint deactivateConstraints:v.constraints];
      NSMutableArray<NSLayoutConstraint*>* c = [NSMutableArray array];
      UIView* wrapper = v.container;
      UIView* content = v.content;
      const auto& m = v.box.margin;
      const bool vertical = !v.parent || record(v.parent).orientation == Orientation::Vertical;
      auto add = [&](NSLayoutConstraint* constraint, UILayoutPriority priority = UILayoutPriorityRequired) {
        constraint.priority = priority;
        [c addObject:constraint];
      };
      // The stack can honor visibility by collapsing the wrapper. Keep
      // containment and size bounds below required to avoid conflicts with
      // the stack's hidden-view zero-size constraints.
      constexpr UILayoutPriority preferred = 999;
      if (vertical) {
        add([content.topAnchor constraintEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
        add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        add([content.leftAnchor constraintGreaterThanOrEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
        add([content.rightAnchor constraintLessThanOrEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        if (v.box.align == Align::Center)
          add([content.centerXAnchor constraintEqualToAnchor:wrapper.centerXAnchor constant:(m.left-m.right)/2]);
        else if (v.box.align == Align::End)
          add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        else {
          add([content.leftAnchor constraintEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
          if (v.box.align == Align::Stretch)
            add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], UILayoutPriorityDefaultHigh);
        }
      } else {
        add([content.leftAnchor constraintEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
        add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        add([content.topAnchor constraintGreaterThanOrEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
        add([content.bottomAnchor constraintLessThanOrEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        if (v.box.align == Align::Center)
          add([content.centerYAnchor constraintEqualToAnchor:wrapper.centerYAnchor constant:(m.top-m.bottom)/2]);
        else if (v.box.align == Align::End)
          add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        else {
          add([content.topAnchor constraintEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
          if (v.box.align == Align::Stretch)
            add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], UILayoutPriorityDefaultHigh);
        }
      }
      auto sizes = [&](NSLayoutDimension* dimension, float min, float max) {
        if (std::isfinite(min) && min > 0) add([dimension constraintGreaterThanOrEqualToConstant:min], preferred);
        if (std::isfinite(max)) add([dimension constraintLessThanOrEqualToConstant:max], preferred);
      };
      if (v.type == Type::Element) {
        add([content.widthAnchor constraintEqualToConstant:0], 1);
        add([content.heightAnchor constraintEqualToConstant:0], 1);
      }
      if (v.type == Type::TextInput || v.type == Type::TextArea)
        add([content.widthAnchor constraintGreaterThanOrEqualToConstant:120], UILayoutPriorityDefaultLow);
      if (v.type == Type::TextArea)
        add([content.heightAnchor constraintGreaterThanOrEqualToConstant:96], UILayoutPriorityDefaultLow);
      if (v.type == Type::Slider || v.type == Type::ProgressBar || v.type == Type::SpinBox || v.dropdown)
        add([content.widthAnchor constraintGreaterThanOrEqualToConstant:100], UILayoutPriorityDefaultLow);
      if (v.type == Type::Separator) {
        auto* thickness = v.orientation == Orientation::Horizontal ? content.heightAnchor : content.widthAnchor;
        add([thickness constraintEqualToConstant:1], UILayoutPriorityDefaultHigh);
      }
      sizes(content.widthAnchor, v.box.limits.min.width, v.box.limits.max.width);
      sizes(content.heightAnchor, v.box.limits.min.height, v.box.limits.max.height);
      const auto axis = vertical ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal;
      [content setContentHuggingPriority:v.box.expand ? UILayoutPriorityDefaultLow - 1 : UILayoutPriorityDefaultHigh
        forAxis:axis];
      v.constraints = c;
      [NSLayoutConstraint activateConstraints:c];
      if (v.rootConstraints)
        v.rootConstraints.lastObject.priority = v.box.expand ? UILayoutPriorityDefaultHigh : 1;
    }

    void place(View& v, int parent, NSUInteger index) {
      UIView* root = host;
      if (!root) throw std::logic_error("UIKit scene is not connected");
      if (parent) {
        auto& p = record(parent);
        if (!isPanel(p.type)) throw std::logic_error("Expected a UIKit panel parent");
        UIStackView* stack = (UIStackView*)p.content;
        if (v.parent == parent) {
          const NSUInteger current = [stack.arrangedSubviews indexOfObjectIdenticalTo:v.container];
          if (current == index) return;
          [stack removeArrangedSubview:v.container];
        } else detach(v);
        if (index > stack.arrangedSubviews.count) throw std::logic_error("Invalid UIKit child index");
        [stack insertArrangedSubview:v.container atIndex:index];
        v.parent = parent;
      } else {
        if (v.container.superview == root && v.parent == 0) return;
        detach(v);
        [root addSubview:v.container];
        UILayoutGuide* area = root.safeAreaLayoutGuide;
        auto* bottom = [v.container.bottomAnchor constraintLessThanOrEqualToAnchor:area.bottomAnchor constant:-24];
        bottom.priority = UILayoutPriorityDefaultLow;
        auto* fillBottom = [v.container.bottomAnchor constraintEqualToAnchor:area.bottomAnchor constant:-24];
        fillBottom.priority = v.box.expand ? UILayoutPriorityDefaultHigh : 1;
        v.rootConstraints = @[
          [v.container.topAnchor constraintEqualToAnchor:area.topAnchor constant:24],
          [v.container.leadingAnchor constraintEqualToAnchor:area.leadingAnchor constant:24],
          [v.container.trailingAnchor constraintEqualToAnchor:area.trailingAnchor constant:-24], bottom, fillBottom
        ];
        [NSLayoutConstraint activateConstraints:v.rootConstraints];
      }
      layout(v);
      updateEnabled();
    }

    void report(std::string_view message) {
      reset();
      UIView* root = host;
      if (!root) return;
      errorView = [[UILabel alloc] init];
      errorView.numberOfLines = 0;
      errorView.text = stringValue(message);
      errorView.translatesAutoresizingMaskIntoConstraints = NO;
      [root addSubview:errorView];
      auto* area = root.safeAreaLayoutGuide;
      [NSLayoutConstraint activateConstraints:@[
        [errorView.leadingAnchor constraintEqualToAnchor:area.leadingAnchor constant:24],
        [errorView.trailingAnchor constraintEqualToAnchor:area.trailingAnchor constant:-24],
        [errorView.topAnchor constraintEqualToAnchor:area.topAnchor constant:24]
      ]];
      NSLog(@"Ladybyte: %@", errorView.text);
    }

    NSString* imagePath(const std::string& uri) {
      NSString* relative = assets[stringValue(uri)];
      return relative ? [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:relative] : nil;
    }

    float dimension(double v) {
      if (v < 0 || !std::isfinite(v) || v > std::numeric_limits<float>::max())
        throw std::invalid_argument("Invalid UIKit layout dimension");
      return static_cast<float>(v);
    }

    float maximum(double v) {
      return v == unbounded ? unbounded : dimension(v);
    }

    float margin(double v) {
      if (!std::isfinite(v) || std::abs(v) > std::numeric_limits<float>::max())
        throw std::invalid_argument("Invalid UIKit margin");
      return static_cast<float>(v);
    }
  }  // namespace

  int createWidget(Type type) {
    mainThread();
    if (!host) throw std::logic_error("UIKit scene is not connected");
    if (serial == std::numeric_limits<int>::max()) throw std::overflow_error("UIKit handles exhausted");
    const int id = ++serial;
    auto v = std::make_unique<View>();
    v->type = type;
    if (isPanel(type)) {
      UIStackView* stack = [[UIStackView alloc] init];
      v->orientation = type == Type::Toolbar ? Orientation::Horizontal : Orientation::Vertical;
      stack.axis = type == Type::Toolbar ? UILayoutConstraintAxisHorizontal : UILayoutConstraintAxisVertical;
      stack.alignment = UIStackViewAlignmentFill;
      stack.distribution = UIStackViewDistributionFill;
      if (type == Type::Toolbar) stack.backgroundColor = UIColor.secondarySystemBackgroundColor;
      v->content = stack;
    } else if (type == Type::Label) {
      UILabel* label = [[UILabel alloc] init];
      label.numberOfLines = 0;
      label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
      label.adjustsFontForContentSizeCategory = YES;
      v->content = label;
    } else if (type == Type::Button || isToggleButton(type)) {
      UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem];
      UIButtonConfiguration* configuration = type == Type::Button
        ? [UIButtonConfiguration filledButtonConfiguration]
        : [UIButtonConfiguration plainButtonConfiguration];
      if (isToggleButton(type)) {
        configuration.imagePadding = 8;
        button.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeading;
      }
      button.configuration = configuration;
      [button addAction:[UIAction actionWithHandler:^(UIAction*) {
        handleEvent(id, 0, 0);
        declarative::update();
      }] forControlEvents:UIControlEventPrimaryActionTriggered];
      v->content = button;
      v->control = button;
    } else if (type == Type::Switch) {
      UIStackView* stack = [[UIStackView alloc] init];
      stack.axis = UILayoutConstraintAxisHorizontal;
      stack.alignment = UIStackViewAlignmentCenter;
      stack.spacing = 8;
      UILabel* caption = [[UILabel alloc] init];
      caption.numberOfLines = 0;
      caption.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
      caption.adjustsFontForContentSizeCategory = YES;
      caption.isAccessibilityElement = NO; // VoiceOver reads the switch's label.
      caption.hidden = YES;
      UISwitch* control = [[UISwitch alloc] init];
      [control addAction:[UIAction actionWithHandler:^(UIAction*) {
        activateSwitch(id);
      }] forControlEvents:UIControlEventValueChanged];
      [stack addArrangedSubview:caption];
      [stack addArrangedSubview:control];
      v->content = stack;
      v->control = control;
      v->switchLabel = caption;
    } else if (type == Type::TextInput || type == Type::TextArea) {
      v->editor = [[LBUIKitEditor alloc] initWithMultiline:type == Type::TextArea action:^(int event) {
        handleEvent(id, event, 0);
        declarative::update();
      }];
      v->content = v->editor.view;
    } else if (type == Type::Slider || type == Type::ProgressBar || type == Type::SpinBox) {
      v->numeric = [[LBUIKitNumber alloc] initWithType:type action:^(int event, double value) {
        handleEvent(id, event, value);
        declarative::update();
      }];
      v->content = v->numeric.view;
    } else if (type == Type::ComboBox || type == Type::Select) {
      v->dropdown = [[LBUIKitDropdown alloc] initWithHost:host action:^(int index) {
        handleEvent(id, 6, index);
        declarative::update();
      }];
      v->content = v->dropdown.view;
    } else if (type == Type::Separator) {
      v->content = [[UIView alloc] init];
      v->content.backgroundColor = UIColor.separatorColor;
      v->content.userInteractionEnabled = NO;
      v->content.isAccessibilityElement = NO;
      v->orientation = Orientation::Horizontal;
    } else if (type == Type::Image) {
      UIImageView* image = [[UIImageView alloc] init];
      image.clipsToBounds = YES;
      image.contentMode = UIViewContentModeScaleAspectFit;
      v->content = image;
    } else if (type == Type::Element) {
      v->content = [[UIView alloc] init];
    } else {
      throw std::invalid_argument("This widget is not implemented by the UIKit backend yet");
    }
    v->container = [[UIView alloc] init];
    v->container.translatesAutoresizingMaskIntoConstraints = NO;
    v->content.translatesAutoresizingMaskIntoConstraints = NO;
    [v->container addSubview:v->content];
    auto& result = *v;
    views.emplace(id, std::move(v));
    layout(result);
    return id;
  }

  void removeWidget(int id) noexcept {
    try {
      mainThread();
      auto found = views.find(id);
      if (found != views.end()) {
        [found->second->editor disconnect];
        [found->second->numeric disconnect];
        [found->second->dropdown disconnect];
        detach(*found->second);
        views.erase(found);
      }
    } catch (...) {}
  }

  bool interactive(int id) {
    mainThread();
    auto found = views.find(id);
    return found != views.end() && enabled(*found->second) && visible(*found->second);
  }

  bool hasImage(const std::string& uri) {
    mainThread();
    NSString* path = imagePath(uri);
    return path && [NSFileManager.defaultManager fileExistsAtPath:path];
  }

  bool selectOpen(int id) {
    mainThread();
    auto& v = record(id);
    if (!v.dropdown) throw std::logic_error("Expected a UIKit dropdown");
    return v.dropdown.isOpen;
  }
  std::string readText(int id) {
    mainThread();
    auto& v = record(id);
    if (!v.editor) throw std::logic_error("Expected a UIKit editor");
    return [v.editor readText];
  }

  std::size_t countGraphemes(std::string_view value) {
    mainThread();
    NSString* string = stringValue(value);
    __block std::size_t result = 0;
    [string enumerateSubstringsInRange:NSMakeRange(0, string.length)
      options:NSStringEnumerationByComposedCharacterSequences | NSStringEnumerationSubstringNotRequired
      usingBlock:^(NSString*, NSRange, NSRange, BOOL*) { ++result; }];
    return result;
  }

  void apply(int id, const char* operation, const std::string& data, double number) {
    mainThread();
    const std::string_view op(operation);
    // CSS is accepted as metadata until UIKit styling is implemented. Do not
    // fail a previously supported LBX starter merely for including its sheet.
    if (op == "validateCss" || op == "css" || op == "classes" || op == "global"
        || op == "scope" || op == "boundary" || op == "finishScope") return;
    if (id == 0) {
      if (op == "reset") { reset(); return; }
      if (op == "start") {
        if (!host) throw std::logic_error("UIKit scene is not connected");
        return;
      }
      if (op == "error") { report(data); return; }
      throw std::logic_error("Unknown UIKit root operation");
    }
    auto& v = record(id);
    if (op == "place") {
      if (!std::isfinite(number) || number < 0 || std::trunc(number) != number)
        throw std::invalid_argument("Invalid UIKit placement index");
      place(v, std::stoi(data), static_cast<NSUInteger>(number));
      return;
    }
    if (op == "id") accessibilityView(v).accessibilityIdentifier = stringValue(data);
    else if (op == "name") { v.accessible = data; updateAccessibility(v); }
    else if (op == "text") {
      if (v.type == Type::Label) ((UILabel*)v.content).text = stringValue(data);
      else if (v.numeric || v.dropdown) { v.text = data; updateAccessibility(v); }
      else if (v.type == Type::Switch) {
        v.text = data;
        v.switchLabel.text = stringValue(data);
        v.switchLabel.hidden = data.empty();
        updateAccessibility(v);
      } else if (v.type == Type::Button || isToggleButton(v.type)) {
        UIButton* button = (UIButton*)v.control;
        UIButtonConfiguration* configuration = button.configuration;
        configuration.title = stringValue(data);
        button.configuration = configuration;
      }
    } else if (op == "checked" && (isToggleButton(v.type) || v.type == Type::Switch)) {
      v.checked = number != 0;
      updateToggle(v);
    } else if (op == "visible") {
      if (v.visible != (number != 0)) {
        v.visible = number != 0;
        v.container.hidden = !v.visible;
        updateEnabled();
      }
    } else if (op == "enabled") {
      if (v.enabled != (number != 0)) { v.enabled = number != 0; updateEnabled(); }
    }
    else if (op == "source" && v.type == Type::Image) {
      if (data == v.source) return;
      UIImage* image = data.empty() ? nullptr : [UIImage imageWithContentsOfFile:imagePath(data)];
      if (!data.empty() && !image) throw std::invalid_argument("Unable to decode image " + data);
      ((UIImageView*)v.content).image = image;
      v.source = data;
    } else if (op == "alt" && v.type == Type::Image) {
      v.alt = data; updateAccessibility(v);
    } else if (op == "imageFit" && v.type == Type::Image) {
      UIViewContentMode mode;
      switch (static_cast<ImageFit>(static_cast<int>(number))) {
        case ImageFit::Natural: mode = UIViewContentModeCenter; break;
        case ImageFit::Stretch: mode = UIViewContentModeScaleToFill; break;
        case ImageFit::Contain: mode = UIViewContentModeScaleAspectFit; break;
        case ImageFit::Cover: mode = UIViewContentModeScaleAspectFill; break;
        default: throw std::invalid_argument("Invalid image fit");
      }
      v.content.contentMode = mode;
    } else if (op == "orientation" && isPanel(v.type)) {
      auto orientation = static_cast<Orientation>(static_cast<int>(number));
      if (orientation == v.orientation) return;
      v.orientation = orientation;
      ((UIStackView*)v.content).axis = v.orientation == Orientation::Vertical
        ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal;
      for (auto& [childId, child] : views) if (child->parent == id) layout(*child);
    } else if (op == "spacing" && isPanel(v.type)) ((UIStackView*)v.content).spacing = dimension(number);
    else if (op == "separatorAxis" && v.type == Type::Separator) {
      const auto orientation = static_cast<Orientation>(static_cast<int>(number));
      if (orientation != Orientation::Horizontal && orientation != Orientation::Vertical)
        throw std::invalid_argument("Invalid separator orientation");
      if (v.orientation != orientation) { v.orientation = orientation; layout(v); }
    } else if (v.numeric && (op == "min" || op == "max" || op == "step" || op == "value" || op == "spinRestore"))
      [v.numeric apply:op number:number];
    else if (v.dropdown && (op == "optionsBegin" || op == "option" || op == "optionsCommit" || op == "selectedIndex"))
      [v.dropdown apply:op data:data number:number];
    else if (v.editor && (op == "textValue" || op == "syncTextValue" || op == "restoreTextValue"
        || op == "cancelComposition" || op == "placeholder" || op == "readOnly" || op == "password"
        || op == "wrap" || op == "acceptTab" || op == "acceptEnter" || op == "selection")) {
      [v.editor apply:op data:data number:number];
      if (op == "placeholder") {
        v.placeholder = data;
        updateAccessibility(v);
      }
    } else {
      const auto before = v.box;
      if (op == "expand") v.box.expand = number != 0;
      else if (op == "align") v.box.align = static_cast<Align>(static_cast<int>(number));
      else if (op == "minWidth") v.box.limits.min.width = dimension(number);
      else if (op == "minHeight") v.box.limits.min.height = dimension(number);
      else if (op == "maxWidth") v.box.limits.max.width = maximum(number);
      else if (op == "maxHeight") v.box.limits.max.height = maximum(number);
      else if (op == "marginTop") v.box.margin.top = margin(number);
      else if (op == "marginRight") v.box.margin.right = margin(number);
      else if (op == "marginBottom") v.box.margin.bottom = margin(number);
      else if (op == "marginLeft") v.box.margin.left = margin(number);
      else throw std::logic_error(std::string("Unsupported UIKit operation: ") + operation);
      if (v.box != before) layout(v);
    }
  }
}

namespace ladybyte::ui::ios_detail {
  void bindHost(UIView* view, NSDictionary* paths) {
    portable_detail::mainThread();
    if (portable_detail::host && portable_detail::host != view)
      throw std::logic_error("The UIKit backend supports one active scene");
    portable_detail::host = view;
    portable_detail::assets = paths;
  }

  void releaseHost() noexcept {
    try {
      portable_detail::mainThread();
      portable_detail::reset();
      portable_detail::assets = nil;
      portable_detail::host = nil;
    } catch (...) {}
  }

  void showError(const char* message) {
    portable_detail::report(message ? message : "Unknown Ladybyte error");
  }
}
