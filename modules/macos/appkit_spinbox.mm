#import "appkit_spinbox.h"
#include "spin_projection.h"
#include "../ios/numeric_projection.h"

#include <algorithm>
#include <stdexcept>

using namespace ladybyte::ui;

namespace {
  NSString* display(double value) {
    const auto text = ios_detail::displayNumber(value);
    return [[NSString alloc] initWithBytes:text.data() length:text.size()
                                    encoding:NSUTF8StringEncoding];
  }

  ladybyte::ui::Size logical(NSSize size) {
    return {float(size.width), float(size.height)};
  }

  NSRect native(appkit_detail::Frame frame) {
    return NSMakeRect(frame.x, frame.y, frame.width, frame.height);
  }
}

// Keep the native NSStepper role and controls. Its internal direction
// sentinel must not be announced as the actual numeric value to VoiceOver.
@interface LBMacDirectionStepper : NSStepper
@property (nonatomic, strong) NSNumber* modelValue;
@property (nonatomic, copy) BOOL (^adjust)(int);
@end

@implementation LBMacDirectionStepper
- (id)accessibilityValue { return self.modelValue; }
- (BOOL)accessibilityPerformIncrement {
  auto adjust = self.adjust;
  return self.enabled && adjust && adjust(1);
}
- (BOOL)accessibilityPerformDecrement {
  auto adjust = self.adjust;
  return self.enabled && adjust && adjust(-1);
}
@end

@interface LBMacSpinBox ()
- (NSTextView*)editingView;
- (NSString*)text;
- (BOOL)hasDraft;
- (void)restore;
- (void)updateRangeState;
- (BOOL)send:(int)event value:(double)value;
- (void)commitDraft;
- (void)step:(NSStepper*)sender;
@end

@implementation LBMacSpinBox {
  NSView* _view;
  NSTextField* _field;
  LBMacDirectionStepper* _stepper;
  NSFont* _defaultFont;
  NSColor* _defaultColor;
  NSColor* _originalFieldBackground;
  BOOL _forcedFieldPaint;
  NSString* _committed;
  double _value;
  Range _range;
  RangeConstraintState _rangeState;
  BOOL _enabled;
  BOOL _projecting;
  void (^_action)(int, double);
  void (^_rangeStateAction)(RangeConstraintState);
}

- (instancetype)initWithAction:(void (^)(int, double))action {
  if (!(self = [super init])) return nil;
  _action = [action copy];
  _enabled = YES;
  _rangeState = RangeConstraintState::InRange;

  _view = [[NSView alloc] init];
  _field = [[NSTextField alloc] init];
  _field.bezeled = YES;
  _field.bordered = YES;
  _field.drawsBackground = YES;
  _field.editable = YES;
  _field.selectable = YES;
  _field.alignment = NSTextAlignmentRight;
  _field.delegate = self;
  _defaultFont = _field.font ?: [NSFont systemFontOfSize:NSFont.systemFontSize];
  _defaultColor = _field.textColor ?: NSColor.textColor;

  _stepper = [[LBMacDirectionStepper alloc] init];
  // Use native up/down controls as direction buttons. The C++ range
  // remains authoritative, even with arbitrary double values and steps.
  _stepper.minValue = -1;
  _stepper.maxValue = 1;
  _stepper.increment = 1;
  _stepper.doubleValue = 0;
  _stepper.valueWraps = NO;
  _stepper.autorepeat = NO;
  _stepper.target = self;
  _stepper.action = @selector(step:);
  __weak LBMacSpinBox* weakSelf = self;
  _stepper.adjust = ^BOOL(int direction) {
    LBMacSpinBox* spin = weakSelf;
    return spin && [spin send:8 value:direction];
  };

  [_view addSubview:_field];
  [_view addSubview:_stepper];
  [self setAccessibleName:nil];
  [self restore];
  return self;
}

- (NSView*)view { return _view; }
- (NSTextField*)controlView { return _field; }
- (NSFont*)defaultFont { return _defaultFont; }

- (NSSize)preferredSize {
  const auto size = appkit_detail::spinPreferredSize(
    logical(_field.intrinsicContentSize), logical(_stepper.intrinsicContentSize));
  return NSMakeSize(size.width, size.height);
}

- (void)layout {
  const auto frames = appkit_detail::spinFrames(logical(_view.bounds.size),
    logical(_field.intrinsicContentSize), logical(_stepper.intrinsicContentSize));
  _field.frame = native(frames.field);
  _stepper.frame = native(frames.stepper);
}

- (void)styleFont:(NSFont*)font color:(NSColor*)color {
  _field.font = font ?: _defaultFont;
  _field.textColor = color ?: _defaultColor;
}

- (void)setForcedFieldBackground:(NSColor*)background {
  // NSStepper has no public per-glyph/pressed color API. Keep the native
  // stepper appearance intact rather than replacing it with drawn buttons.
  if(background) {
    if(!_forcedFieldPaint)_originalFieldBackground=_field.backgroundColor;
    _field.backgroundColor=background;_forcedFieldPaint=YES;
  } else if(_forcedFieldPaint) {
    _field.backgroundColor=_originalFieldBackground;
    _originalFieldBackground=nil;_forcedFieldPaint=NO;
  }
}
- (void)setAccessibleName:(NSString*)name {
  NSString* label = name.length ? name : @"Value";
  [_field setAccessibilityLabel:label];
  [_stepper setAccessibilityLabel:[@"Adjust " stringByAppendingString:label]];
}

- (NSTextView*)editingView {
  NSText* editor = _field.currentEditor;
  return [editor isKindOfClass:NSTextView.class] ? (NSTextView*)editor : nil;
}

- (NSString*)text {
  NSTextView* editor = [self editingView];
  return editor ? editor.string : _field.stringValue ?: @"";
}

- (BOOL)hasDraft { return ![[self text] isEqualToString:_committed]; }
- (void)setRangeStateAction:(void (^)(RangeConstraintState))action {
  _rangeStateAction = [action copy];
}
- (void)updateRangeState {
  auto state=RangeConstraintState::None;
  if (![self editingView].hasMarkedText) {
    if (![self hasDraft]) state=detail::classifyRange(_range,_value);
    else {
      NSData* data=[[self text] dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
      if(data.length) state=detail::classifyRange(_range,detail::parseSpinDecimal(
        std::string_view(static_cast<const char*>(data.bytes),data.length)));
    }
  }
  if(_rangeState==state)return;
  _rangeState=state;
  if(_rangeStateAction)_rangeStateAction(state);
}

- (void)restore {
  NSString* committed = display(_value);
  _committed = committed;
  if (_projecting) return;
  _projecting = YES;
  NSTextView* editor = [self editingView];
  if (editor.hasMarkedText) [editor unmarkText];
  const auto selection = editor ? editor.selectedRange : NSMakeRange(0, 0);
  const bool changedText = editor && ![editor.string isEqualToString:committed];
  if (changedText) editor.string = committed;
  if (![_field.stringValue isEqualToString:committed]) _field.stringValue = committed;
  if (changedText) {
    const auto start = std::min(selection.location, committed.length);
    const auto length = std::min(selection.length, committed.length - start);
    editor.selectedRange = NSMakeRange(start, length);
  }
  const bool changedValue = ![_stepper.modelValue isEqualToNumber:@(_value)];
  _stepper.modelValue = @(_value);
  _projecting = NO;
  [self updateRangeState];
  if (changedValue && _stepper.window) {
    NSAccessibilityPostNotification(_stepper, NSAccessibilityValueChangedNotification);
  }
}

- (BOOL)send:(int)event value:(double)value {
  __attribute__((objc_precise_lifetime)) LBMacSpinBox* keepAlive = self;
  if (!_enabled || !_action || _projecting || [self editingView].hasMarkedText) return NO;
  auto action = _action;
  action(event, value);
  // A listener can detach the control or publish a different model value.
  if (_action) [self restore];
  return YES;
}

- (void)commitDraft {
  if (!_enabled || !_action || _projecting || [self editingView].hasMarkedText) return;
  if (![self hasDraft]) return; // A rounded display must not change the exact model.
  NSData* bytes = [[self text] dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if (bytes.length) {
    if (const auto value = ios_detail::parseDecimal(std::string_view(
          static_cast<const char*>(bytes.bytes), bytes.length))) {
      [self send:7 value:*value];
      return;
    }
  }
  [self restore]; // malformed/overflowing decimal, no event
}

- (void)step:(NSStepper*)sender {
  const int direction = appkit_detail::spinDirection(sender.doubleValue);
  sender.doubleValue = 0;
  if (direction) [self send:8 value:direction];
}

- (void)controlTextDidBeginEditing:(NSNotification*)note {
  if (!_projecting) [[self editingView] selectAll:nil];
}

- (void)controlTextDidChange:(NSNotification*)note {
  if (!_projecting) [self updateRangeState];
}

- (void)controlTextDidEndEditing:(NSNotification*)note {
  if (!_projecting && _action) [self restore]; // focus loss discards the draft
}

- (BOOL)control:(NSControl*)control textView:(NSTextView*)editor doCommandBySelector:(SEL)command {
  if (control != _field || !_enabled || !_action || editor.hasMarkedText) return NO;
  if (command == @selector(insertNewline:) || command == @selector(insertNewlineIgnoringFieldEditor:)) {
    [self commitDraft];
    return YES;
  }
  if (command == @selector(cancelOperation:)) {
    [self restore];
    return YES;
  }
  // Leave native text navigation, shortcuts, selection and IME intact.
  NSEvent* event = NSApp.currentEvent;
  const auto modifiers = event.modifierFlags;
  if (modifiers & (NSEventModifierFlagCommand | NSEventModifierFlagControl
      | NSEventModifierFlagOption | NSEventModifierFlagShift)) return NO;
  if (command == @selector(moveUp:) || command == @selector(moveDown:)) {
    [self send:8 value:command == @selector(moveUp:) ? 1 : -1];
    return YES;
  }
  if (![self hasDraft]) {
    NSString* keys = event.type == NSEventTypeKeyDown ? event.charactersIgnoringModifiers : nil;
    const unichar key = keys.length == 1 ? [keys characterAtIndex:0] : 0;
    if (key == NSHomeFunctionKey || key == NSEndFunctionKey) {
      [self send:9 value:key == NSHomeFunctionKey ? -1 : 1];
      return YES;
    }
    if (command == @selector(moveToBeginningOfDocument:) || command == @selector(scrollToBeginningOfDocument:)) {
      [self send:9 value:-1];
      return YES;
    }
    if (command == @selector(moveToEndOfDocument:) || command == @selector(scrollToEndOfDocument:)) {
      [self send:9 value:1];
      return YES;
    }
  }
  return NO;
}

- (void)apply:(std::string_view)op number:(double)number {
  if (op == "value") {
    const bool changed = _value != number;
    _value = number;
    if (changed) [self restore];
  } else if (op == "spinRestore") {
    [self restore];
  } else if (op == "min") _range.minimum=number;
  else if (op == "max") _range.maximum=number;
  else if (op == "step") _range.step=number;
  else throw std::logic_error("Unsupported AppKit SpinBox operation");
  // The committed value and step policy still belong to the C++ model.
  // Local bounds only classify the displayed draft.
  [self updateRangeState];
}

- (void)setEnabled:(BOOL)enabled {
  if (_enabled == enabled) return;
  _enabled = enabled;
  _field.enabled = enabled;
  _stepper.enabled = enabled;
  if (!enabled) {
    [self restore];
    NSWindow* window = _field.window;
    if (window.firstResponder == [self editingView] || window.firstResponder == _field
        || window.firstResponder == _stepper) [window makeFirstResponder:nil];
  }
}

- (void)disconnect {
  _action = nil;
  _rangeStateAction = nil;
  _field.delegate = nil;
  _stepper.target = nil;
  _stepper.adjust = nil;
  NSWindow* window = _field.window;
  if (window.firstResponder == [self editingView] || window.firstResponder == _field
      || window.firstResponder == _stepper) [window makeFirstResponder:nil];
}
@end
