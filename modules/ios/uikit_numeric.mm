#import "uikit_numeric.h"
#include "numeric_projection.h"
#include "uikit_style.h"

#include <initializer_list>
#include <optional>
#include <stdexcept>

using namespace ladybyte::ui;

namespace {
  NSString* display(double value) {
    const auto string = ios_detail::displayNumber(value);
    return [[NSString alloc] initWithBytes:string.data() length:string.size()
                                encoding:NSUTF8StringEncoding];
  }

  UIKeyCommand* key(NSString* input, SEL action) {
    auto* command = [UIKeyCommand keyCommandWithInput:input modifierFlags:0 action:action];
    command.wantsPriorityOverSystemBehavior = YES;
    return command;
  }
}

// The native text field keeps its caret/selection and clipboard behavior
// while editing. Only unmodified numeric navigation keys are intercepted.
@interface LBSpinField : UITextField
@property(nonatomic, copy) BOOL (^hasDraft)(void);
@property(nonatomic, copy) void (^command)(int, double);
@end
@implementation LBSpinField
- (NSArray<UIKeyCommand*>*)keyCommands {
  if (self.markedTextRange || !self.enabled) return super.keyCommands;
  NSMutableArray<UIKeyCommand*>* commands = [NSMutableArray arrayWithArray:
    super.keyCommands ?: @[]];
  [commands addObject:key(UIKeyInputUpArrow, @selector(increment:))];
  [commands addObject:key(UIKeyInputDownArrow, @selector(decrement:))];
  [commands addObject:key(UIKeyInputEscape, @selector(cancel:))];
  if (self.hasDraft && !self.hasDraft()) {
    [commands addObject:key(UIKeyInputHome, @selector(minimum:))];
    [commands addObject:key(UIKeyInputEnd, @selector(maximum:))];
  }
  return commands;
}
- (void)increment:(UIKeyCommand*)sender { if (self.command) self.command(8, 1); }
- (void)decrement:(UIKeyCommand*)sender { if (self.command) self.command(8, -1); }
- (void)minimum:(UIKeyCommand*)sender {
  if (self.command && self.hasDraft && !self.hasDraft()) self.command(9, -1);
}
- (void)maximum:(UIKeyCommand*)sender {
  if (self.command && self.hasDraft && !self.hasDraft()) self.command(9, 1);
}
- (void)cancel:(UIKeyCommand*)sender { if (self.command) self.command(0, 0); }
@end

// Use the original native system buttons and public state-specific paint.
// A one-point solid color image is stretched by UIButton; input tracking,
// native keyboard activation and accessibility remain the system's job.
namespace {
  UIImage* solidButtonBackground(UIColor* color) {
    UIGraphicsImageRenderer* renderer=[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(1,1)];
    return [renderer imageWithActions:^(UIGraphicsImageRendererContext* context) {
      [color setFill];
      UIRectFill(CGRectMake(0,0,1,1));
    }];
  }
}

// UIKit has separate native controls for known and unknown progress.
// Keep a single accessible wrapper and use the native activity indicator
// only when the application explicitly requests unknown progress.
@interface LBUIKitProgressHost : UIView
@property(nonatomic, readonly) UIProgressView* progress;
@property(nonatomic, readonly) UIActivityIndicatorView* activity;
@property(nonatomic) BOOL unknown;
@property(nonatomic) BOOL presented;
- (void)refreshAnimation;
@end
@implementation LBUIKitProgressHost
- (instancetype)init {
  if(!(self=[super initWithFrame:CGRectZero]))return nil;
  _progress=[[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
  _activity=[[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
  _activity.hidesWhenStopped=NO;
  _progress.isAccessibilityElement=NO;_activity.isAccessibilityElement=NO;
  _progress.translatesAutoresizingMaskIntoConstraints=NO;_activity.translatesAutoresizingMaskIntoConstraints=NO;
  [self addSubview:_progress];[self addSubview:_activity];
  [NSLayoutConstraint activateConstraints:@[
    [_progress.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
    [_progress.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
    [_progress.centerYAnchor constraintEqualToAnchor:self.centerYAnchor],
    [_activity.centerXAnchor constraintEqualToAnchor:self.centerXAnchor],
    [_activity.centerYAnchor constraintEqualToAnchor:self.centerYAnchor]]];
  self.isAccessibilityElement=YES;self.userInteractionEnabled=NO;self.clipsToBounds=YES;
  [self refreshAnimation];
  return self;
}
- (CGSize)intrinsicContentSize {
  CGSize p=_progress.intrinsicContentSize;
  return CGSizeMake(MAX(100,p.width),MAX(p.height,_activity.intrinsicContentSize.height));
}
- (void)setUnknown:(BOOL)unknown { _unknown=unknown;[self refreshAnimation]; }
- (void)setPresented:(BOOL)presented { _presented=presented;[self refreshAnimation]; }
- (void)didMoveToWindow { [super didMoveToWindow];[self refreshAnimation]; }
- (void)refreshAnimation {
  _progress.hidden=_unknown;_activity.hidden=!_unknown;
  const BOOL running=_unknown&&_presented&&self.window;
  if(running&&!_activity.isAnimating)[_activity startAnimating];
  else if(!running&&_activity.isAnimating)[_activity stopAnimating];
}
@end

@interface LBUIKitNumber ()
- (void)updateRangeState;
@end

@implementation LBUIKitNumber {
  Range _range;
  double _value;
  BOOL _enabled;
  BOOL _meter;
  UIView* _view;
  UISlider* _slider;
  UIProgressView* _progress;
  LBUIKitProgressHost* _progressHost;
  UIColor* _originalProgressTint;
  UIColor* _originalTrackTint;
  UIColor* _originalActivityColor;
  BOOL _forcedProgressPaint;
  BOOL _indeterminate;
  LBSpinField* _field;
  UIButton* _minus;
  UIButton* _plus;
  std::optional<ios_detail::ForcedPickerPaint> _forcedPickerPaint;
  UIColor* _originalFieldBackground;
  BOOL _forcedFieldPaint;
  NSString* _committed;
  ios_detail::SliderGesture _gesture;
  void (^_action)(int, double);
  void (^_rangeStateAction)(RangeConstraintState);
  RangeConstraintState _rangeState;
}

- (instancetype)initWithType:(Type)type action:(void (^)(int, double))action {
  if (!(self = [super init])) return nil;
  _action = [action copy];
  _enabled = YES;
  _rangeState = RangeConstraintState::InRange;
  __weak LBUIKitNumber* weakSelf = self;
  if (type == Type::Slider) {
    _slider = [[UISlider alloc] init];
    _slider.minimumValue = 0;
    _slider.maximumValue = 1;
    _slider.continuous = YES;
    [_slider addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number sliderChanged];
    }] forControlEvents:UIControlEventValueChanged];
    [_slider addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number beginDrag];
    }] forControlEvents:UIControlEventTouchDown];
    [_slider addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number endDrag];
    }] forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    [_slider addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number cancelDrag];
    }] forControlEvents:UIControlEventTouchCancel];
    _view = _slider;
  } else if (type == Type::ProgressBar || type == Type::Meter) {
    _meter = type == Type::Meter;
    if(!_meter) {
      _progressHost=[[LBUIKitProgressHost alloc] init];
      _progress=_progressHost.progress;
      _originalProgressTint=_progress.progressTintColor;
      _originalTrackTint=_progress.trackTintColor;
      _originalActivityColor=_progressHost.activity.color;
      _view=_progressHost;
    } else {
      _progress = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
      _progress.userInteractionEnabled = NO;
      _view = _progress;
    }
  } else if (type == Type::SpinBox) {
    _field = [[LBSpinField alloc] init];
    _field.delegate = self;
    [_field addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number updateRangeState];
    }] forControlEvents:UIControlEventEditingChanged];
    _field.borderStyle = UITextBorderStyleRoundedRect;
    _field.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    _field.adjustsFontForContentSizeCategory = YES;
    // Unlike decimalPad, this keyboard includes both a minus and Return.
    _field.keyboardType = UIKeyboardTypeNumbersAndPunctuation;
    _field.autocorrectionType = UITextAutocorrectionTypeNo;
    _field.spellCheckingType = UITextSpellCheckingTypeNo;
    _field.returnKeyType = UIReturnKeyDone;
    _field.accessibilityLabel = @"Value";
    _field.hasDraft = ^BOOL {
      LBUIKitNumber* number = weakSelf;
      return number && [number hasDraft];
    };
    _field.command = ^(int event, double value) {
      LBUIKitNumber* number = weakSelf;
      [number spinCommand:event value:value];
    };
    _minus = [UIButton buttonWithType:UIButtonTypeSystem];
    _plus = [UIButton buttonWithType:UIButtonTypeSystem];
    [_minus setTitle:@"−" forState:UIControlStateNormal];
    [_plus setTitle:@"+" forState:UIControlStateNormal];
    _minus.accessibilityLabel = @"Decrease value";
    _plus.accessibilityLabel = @"Increase value";
    [_minus addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number spinCommand:8 value:-1];
    }] forControlEvents:UIControlEventPrimaryActionTriggered];
    [_plus addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitNumber* number = weakSelf;
      [number spinCommand:8 value:1];
    }] forControlEvents:UIControlEventPrimaryActionTriggered];
    UIStackView* stack = [[UIStackView alloc] init];
    stack.axis = UILayoutConstraintAxisHorizontal;
    stack.alignment = UIStackViewAlignmentCenter;
    stack.spacing = 4;
    for (UIButton* button : {_minus, _plus}) {
      // Prefer a usable touch target without making narrow layouts
      // unsatisfiable; the shared Box constraints still take precedence.
      button.translatesAutoresizingMaskIntoConstraints = NO;
      auto* width = [button.widthAnchor constraintGreaterThanOrEqualToConstant:44];
      auto* height = [button.heightAnchor constraintGreaterThanOrEqualToConstant:44];
      width.priority = height.priority = UILayoutPriorityDefaultHigh;
      [NSLayoutConstraint activateConstraints:@[width, height]];
    }
    _field.translatesAutoresizingMaskIntoConstraints = NO;
    [stack addArrangedSubview:_minus];
    [stack addArrangedSubview:_field];
    [stack addArrangedSubview:_plus];
    _view = stack;
    [self restoreSpin];
  } else throw std::invalid_argument("Expected a numeric UIKit widget");
  [self project];
  return self;
}

- (UIView*)view { return _view; }
- (UIView*)controlView { return _field ? (UIView*)_field : _view; }

// The determinate progress and indeterminate spinner are children of a
// native wrapper. Palette changes affect both without switching mode or
// synthesizing a progress fraction. Meter/slider use StyleTarget directly.
- (void)setForcedProgressTint:(UIColor*)fill track:(UIColor*)track {
  if(!_progressHost)return;
  if(fill&&track) {
    _progress.progressTintColor=fill;_progress.trackTintColor=track;
    _progressHost.activity.color=fill;_forcedProgressPaint=YES;
  } else if(_forcedProgressPaint) {
    _progress.progressTintColor=_originalProgressTint;_progress.trackTintColor=_originalTrackTint;
    _progressHost.activity.color=_originalActivityColor;_forcedProgressPaint=NO;
  }
}

- (void)setForcedPickerPaint:(const std::optional<ios_detail::ForcedPickerPaint>&)paint {
  if(!_field)return;
  for(UIButton* button:{_minus,_plus}) {
    if(paint) {
      // StyleTarget has already updated the normal title from author CSS,
      // so always project the separate semantic button foreground.
      [button setTitleColor:ios_detail::uiColor(paint->button(false).foreground) forState:UIControlStateNormal];
      if(_forcedPickerPaint!=paint) {
        for(UIControlState state:std::initializer_list<UIControlState>{UIControlStateNormal,UIControlStateHighlighted,UIControlStateDisabled,
                        static_cast<UIControlState>(UIControlStateHighlighted|UIControlStateDisabled)}) {
          const auto colors=paint->button(bool(state&UIControlStateHighlighted),!(state&UIControlStateDisabled));
          [button setBackgroundImage:solidButtonBackground(ios_detail::uiColor(colors.background)) forState:state];
          if(state!=UIControlStateNormal)
            [button setTitleColor:ios_detail::uiColor(colors.foreground) forState:state];
        }
      }
    } else if(_forcedPickerPaint) {
      // These system buttons have no custom images or alternate title
      // colors at construction. Normal title was restored by StyleTarget.
      for(UIControlState state:std::initializer_list<UIControlState>{UIControlStateNormal,UIControlStateHighlighted,UIControlStateDisabled,
                      static_cast<UIControlState>(UIControlStateHighlighted|UIControlStateDisabled)}) {
        [button setBackgroundImage:nil forState:state];
        if(state!=UIControlStateNormal)[button setTitleColor:nil forState:state];
      }
    }
  }
  _forcedPickerPaint=paint;
  if(paint) {
    if(!_forcedFieldPaint)_originalFieldBackground=_field.backgroundColor;
    _field.backgroundColor=ios_detail::uiColor(paint->field);
    _field.tintColor=ios_detail::uiColor(paint->fieldInk);
    _forcedFieldPaint=YES;
  } else if(_forcedFieldPaint) {
    _field.backgroundColor=_originalFieldBackground;
    _field.tintColor=nil;_originalFieldBackground=nil;_forcedFieldPaint=NO;
  }
}

- (void)project {
  if (_slider) {
    [_slider setValue:static_cast<float>(ios_detail::fraction(_range, _value)) animated:NO];
    _slider.accessibilityValue = display(_value);
  }
  if (_progress) {
    // The value remains determinate in the model even while hidden.
    const float fraction=static_cast<float>(ios_detail::fraction(_range,_value));
    [_progress setProgress:fraction animated:NO];
    if(_progressHost) {
      _progressHost.unknown=_indeterminate;
      _progressHost.accessibilityValue=_indeterminate?NSLocalizedString(@"In progress",nil):
        [NSNumberFormatter localizedStringFromNumber:@(fraction) numberStyle:NSNumberFormatterPercentStyle];
    }
    if (_meter) {
      _progress.accessibilityValue = display(_value);
      _progress.isAccessibilityElement = YES;
    }
  }
}

- (void)beginDrag { _gesture.reset(); }
- (void)cancelDrag { _gesture.reset(); [self project]; }

- (void)sendSlider:(BOOL)commit {
  __attribute__((objc_precise_lifetime)) LBUIKitNumber* keepAlive = self;
  if (!_enabled || !_action) { [self cancelDrag]; return; }
  if (const auto event = _gesture.event(_range, _value, _slider.value, commit)) {
    auto action = _action;
    action(event->code, event->value);
  }
  // The C++ callback may adjust the range/value or remove this widget.
  if (_action) [self project];
}
- (void)sliderChanged { [self sendSlider:!_slider.isTracking]; }
- (void)endDrag { [self sendSlider:YES]; }

- (BOOL)hasDraft { return ![_field.text isEqualToString:_committed]; }
- (void)setRangeStateAction:(void (^)(RangeConstraintState))action {
  _rangeStateAction = [action copy];
}
- (void)updateRangeState {
  if (!_field) return;
  auto state=RangeConstraintState::None;
  if (!_field.markedTextRange) {
    if (![self hasDraft]) state=detail::classifyRange(_range,_value);
    else {
      NSData* data=[_field.text dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
      if(data.length) state=detail::classifyRange(_range,detail::parseSpinDecimal(
        std::string_view(static_cast<const char*>(data.bytes),data.length)));
    }
  }
  if(_rangeState==state)return;
  _rangeState=state;
  if(_rangeStateAction)_rangeStateAction(state);
}
- (void)restoreSpin {
  _committed = display(_value);
  if (_field.markedTextRange) [_field unmarkText];
  if (![_field.text isEqualToString:_committed]) _field.text = _committed;
  [self updateRangeState];
}
- (void)spinCommand:(int)event value:(double)value {
  __attribute__((objc_precise_lifetime)) LBUIKitNumber* keepAlive = self;
  if (!_enabled || !_action || _field.markedTextRange) return;
  if (event) {
    auto action = _action;
    action(event, value);
  }
  if (_action) [self restoreSpin];
}

- (void)textFieldDidBeginEditing:(UITextField*)field { [field selectAll:nil]; }
- (void)textFieldDidEndEditing:(UITextField*)field { [self restoreSpin]; }
- (BOOL)textFieldShouldReturn:(UITextField*)field {
  if (field.markedTextRange) return YES;
  if (![self hasDraft]) return NO;
  NSData* data = [field.text dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if (data && data.length) {
    if (const auto value = ios_detail::parseDecimal(std::string_view(
          static_cast<const char*>(data.bytes), data.length))) {
      [self spinCommand:7 value:*value];
      return NO;
    }
  }
  [self restoreSpin];
  return NO;
}

- (void)apply:(std::string_view)op number:(double)number {
  if (op == "min") _range.minimum = number;
  else if (op == "max") _range.maximum = number;
  else if (op == "step") _range.step = number;
  else if (op == "value") {
    const bool changed = _value != number;
    _value = number;
    if (_field && changed) [self restoreSpin];
  } else if(op=="indeterminate"&&_progressHost) _indeterminate=number!=0;
  else if (op == "spinRestore" && _field) [self restoreSpin];
  else throw std::logic_error("Unsupported UIKit numeric operation");
  [self project];
  [self updateRangeState];
}

- (void)setEnabled:(BOOL)enabled {
  if (_enabled == enabled) return;
  _enabled = enabled;
  _slider.enabled = enabled;
  _field.enabled = enabled;
  _minus.enabled = enabled;
  _plus.enabled = enabled;
  if (!enabled) {
    if (_slider) [self cancelDrag];
    if (_field) {
      [self restoreSpin];
      [_field resignFirstResponder];
    }
  }
}

- (void)setPresented:(BOOL)presented { _progressHost.presented=presented; }

- (void)disconnect {
  _progressHost.presented=NO;
  _action = nil;
  _rangeStateAction = nil;
  _field.command = nil;
  _field.hasDraft = nil;
  _field.delegate = nil;
  [_field resignFirstResponder];
}
@end
