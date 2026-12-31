#import "uikit_editor.h"
#import "uikit_dropdown.h"

#include <algorithm>
#include <initializer_list>
#include <stdexcept>

namespace {
  NSString* nsText(std::string_view value) {
    if (value.contains('\0')) throw std::invalid_argument("Invalid UIKit text");
    NSString* text = [[NSString alloc] initWithBytes:value.data() length:value.size()
                                            encoding:NSUTF8StringEncoding];
    if (!text) throw std::invalid_argument("Invalid UIKit UTF-8");
    return text;
  }

  // UIKit positions are UTF-16 offsets; the API takes UTF-8 byte offsets.
  // Stop before any grapheme that would extend past the requested offset.
  NSUInteger selectionOffset(NSString* text, std::size_t byte) {
    __block std::size_t used = 0;
    __block NSUInteger offset = 0;
    [text enumerateSubstringsInRange:NSMakeRange(0, text.length)
      options:NSStringEnumerationByComposedCharacterSequences
      usingBlock:^(NSString* segment, NSRange range, NSRange, BOOL* stop) {
        const auto size = [segment lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
        if (size > byte - used) { *stop = YES; return; }
        used += size;
        offset = NSMaxRange(range);
      }];
    return offset;
  }

  NSRange selection(id<UITextInput> input) {
    UITextRange* range = input.selectedTextRange;
    if (!range) return NSMakeRange(NSNotFound, 0);
    const auto start = [input offsetFromPosition:input.beginningOfDocument toPosition:range.start];
    const auto end = [input offsetFromPosition:input.beginningOfDocument toPosition:range.end];
    if (start < 0 || end < start) return NSMakeRange(NSNotFound, 0);
    return NSMakeRange(static_cast<NSUInteger>(start), static_cast<NSUInteger>(end - start));
  }

  void selectRange(id<UITextInput> input, NSRange range, NSUInteger length) {
    if (range.location == NSNotFound) range = NSMakeRange(length, 0);
    range.location = std::min(range.location, length);
    range.length = std::min(range.length, length - range.location);
    UITextPosition* start = [input positionFromPosition:input.beginningOfDocument offset:range.location];
    UITextPosition* end = [input positionFromPosition:input.beginningOfDocument offset:NSMaxRange(range)];
    if (start && end) input.selectedTextRange = [input textRangeFromPosition:start toPosition:end];
  }
}

// Secure fields rely on UIKit's secureTextEntry. Also prohibit the standard
// selection-menu copy/cut actions while secure.
@interface LBTextField : UITextField
@property(nonatomic, copy) void (^showSuggestions)(void);
@end
@implementation LBTextField
- (NSArray<UIKeyCommand*>*)keyCommands {
  if (!self.showSuggestions || self.markedTextRange) return super.keyCommands;
  NSMutableArray<UIKeyCommand*>* commands = [NSMutableArray arrayWithArray:super.keyCommands ?: @[]];
  UIKeyCommand* key = [UIKeyCommand keyCommandWithInput:UIKeyInputDownArrow modifierFlags:0 action:@selector(openSuggestions:)];
  key.wantsPriorityOverSystemBehavior = YES;
  [commands addObject:key];
  return commands;
}
- (void)openSuggestions:(UIKeyCommand*)key { if (self.showSuggestions) self.showSuggestions(); }
- (BOOL)canPerformAction:(SEL)action withSender:(id)sender {
  if (self.secureTextEntry && (action == @selector(copy:) || action == @selector(cut:))) return NO;
  return [super canPerformAction:action withSender:sender];
}
- (void)copy:(id)sender { if (!self.secureTextEntry) [super copy:sender]; }
- (void)cut:(id)sender { if (!self.secureTextEntry) [super cut:sender]; }
@end

@interface LBTextView : UITextView
@property(nonatomic) BOOL acceptsTab;
@property(nonatomic, copy) void (^submitAction)(void);
@end
@implementation LBTextView
- (NSArray<UIKeyCommand*>*)keyCommands {
  if (self.markedTextRange) return super.keyCommands;
  NSMutableArray<UIKeyCommand*>* commands = [NSMutableArray array];
  if (super.keyCommands) [commands addObjectsFromArray:super.keyCommands];
  if (self.acceptsTab && self.editable) {
    UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(insertTab:)];
    tab.wantsPriorityOverSystemBehavior = YES;
    [commands addObject:tab];
  }
  for (UIKeyModifierFlags modifier : {UIKeyModifierControl, UIKeyModifierCommand}) {
    UIKeyCommand* submit = [UIKeyCommand keyCommandWithInput:@"\r" modifierFlags:modifier action:@selector(submit:)];
    submit.wantsPriorityOverSystemBehavior = YES;
    [commands addObject:submit];
  }
  return commands;
}
- (void)insertTab:(UIKeyCommand*)command {
  if (!self.markedTextRange && self.editable) [self insertText:@"\t"];
}
- (void)submit:(UIKeyCommand*)command {
  if (!self.markedTextRange && self.submitAction) self.submitAction();
}
@end

@implementation LBUIKitEditor {
  LBTextField* _field;
  LBUIKitDropdown* _suggestionPicker;
  std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint> _suggestionPaint;
  __weak UIView* _suggestionHost;
  void (^_suggestionAction)(int);
  NSUInteger _suggestionCount;
  std::string _suggestionValue;
  bool _suggestionDisabled;
  LBTextView* _area;
  NSTextStorage* _storage;
  UILabel* _placeholder;
  UIView* _view;
  void (^_action)(int);
  void (^_displayedEmptyAction)(BOOL);
  NSString* _committed;
  NSRange _snapshot, _pendingSelection;
  BOOL _enabled, _readOnly, _acceptEnter, _projecting, _composing, _wrapConfigured, _wrap;
  NSInteger _direction;
  BOOL _directionPending;
  BOOL _forcedCaretTint;
}

- (instancetype)initWithMultiline:(BOOL)multiline action:(void (^)(int))action {
  if (!(self = [super init])) return nil;
  _action = [action copy];
  _committed = @"";
  _snapshot = _pendingSelection = NSMakeRange(NSNotFound, 0);
  _enabled = YES;
  _direction = -1;
  _acceptEnter = multiline;
  if (multiline) {
    // Use TextKit 1 explicitly for the shared no-wrap option on iOS 15+.
    _storage = [[NSTextStorage alloc] init];
    NSLayoutManager* manager = [[NSLayoutManager alloc] init];
    NSTextContainer* container = [[NSTextContainer alloc] initWithSize:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)];
    [_storage addLayoutManager:manager];
    [manager addTextContainer:container];
    _area = [[LBTextView alloc] initWithFrame:CGRectZero textContainer:container];
    _area.delegate = self;
    _area.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    _area.adjustsFontForContentSizeCategory = YES;
    _area.backgroundColor = UIColor.secondarySystemBackgroundColor;
    _area.scrollEnabled = YES;
    _area.alwaysBounceVertical = YES;
    _area.allowsEditingTextAttributes = NO;
    __weak LBUIKitEditor* weakSelf = self;
    _area.submitAction = ^{ LBUIKitEditor* editor = weakSelf; [editor submit]; };
    _view = [[UIView alloc] init];
    _area.translatesAutoresizingMaskIntoConstraints = NO;
    [_view addSubview:_area];
    _placeholder = [[UILabel alloc] init];
    _placeholder.font = _area.font;
    _placeholder.adjustsFontForContentSizeCategory = YES;
    _placeholder.textColor = UIColor.placeholderTextColor;
    _placeholder.numberOfLines = 0;
    _placeholder.userInteractionEnabled = NO;
    _placeholder.isAccessibilityElement = NO;
    _placeholder.translatesAutoresizingMaskIntoConstraints = NO;
    [_view addSubview:_placeholder];
    const auto inset = _area.textContainerInset;
    const auto padding = _area.textContainer.lineFragmentPadding;
    [NSLayoutConstraint activateConstraints:@[
      [_area.topAnchor constraintEqualToAnchor:_view.topAnchor],
      [_area.bottomAnchor constraintEqualToAnchor:_view.bottomAnchor],
      [_area.leadingAnchor constraintEqualToAnchor:_view.leadingAnchor],
      [_area.trailingAnchor constraintEqualToAnchor:_view.trailingAnchor],
      [_placeholder.topAnchor constraintEqualToAnchor:_area.topAnchor constant:inset.top],
      [_placeholder.leadingAnchor constraintEqualToAnchor:_area.leadingAnchor constant:inset.left + padding],
      [_placeholder.trailingAnchor constraintLessThanOrEqualToAnchor:_area.trailingAnchor constant:-inset.right - padding]
    ]];
  } else {
    _field = [[LBTextField alloc] init];
    _field.delegate = self;
    _field.borderStyle = UITextBorderStyleRoundedRect;
    _field.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    _field.adjustsFontForContentSizeCategory = YES;
    __weak LBUIKitEditor* weakSelf = self;
    [_field addAction:[UIAction actionWithHandler:^(UIAction*) {
      LBUIKitEditor* editor = weakSelf;
      [editor changed];
    }] forControlEvents:UIControlEventEditingChanged];
    _view = _field;
  }
  _field.textAlignment = _area.textAlignment = _placeholder.textAlignment = NSTextAlignmentNatural;
  [self refreshPlaceholder];
  return self;
}

- (UIView*)view { return _view; }
- (UILabel*)placeholderView { return _placeholder; }
- (UIView*)controlView { return _field ? (UIView*)_field : _area; }
- (id<UITextInput>)input { return _field ? (id<UITextInput>)_field : _area; }
- (NSString*)text { return (_field ? _field.text : _area.text) ?: @""; }

- (void)refreshPlaceholder {
  _placeholder.hidden = self.text.length != 0;
}
- (BOOL)displayedValueEmpty { return self.text.length == 0; }
- (void)setDisplayedEmptyAction:(void (^)(BOOL))action {
  _displayedEmptyAction = [action copy];
}
- (void)notifyDisplayedEmpty {
  if (_displayedEmptyAction) _displayedEmptyAction(self.displayedValueEmpty);
}

- (std::string)readText {
  NSData* bytes = [self.text dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if (!bytes) throw std::invalid_argument("Invalid UIKit editor text");
  if (bytes.length == 0) return {};
  return std::string(static_cast<const char*>(bytes.bytes), bytes.length);
}

- (void)setTextDirection:(NSInteger)direction {
  if (_direction == direction) return;
  _direction = direction;
  _directionPending = YES;
  [self updateTextDirection];
}

- (void)updateTextDirection {
  if (!_directionPending || self.input.markedTextRange) return;
  _directionPending = NO;
  const auto alignment = _direction < 0 ? NSTextAlignmentNatural
    : _direction == 1 ? NSTextAlignmentRight : NSTextAlignmentLeft;
  const auto writing = _direction < 0 ? NSWritingDirectionNatural
    : _direction == 1 ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
  BOOL wasProjecting = _projecting;
  _projecting = YES;
  _field.textAlignment = _area.textAlignment = _placeholder.textAlignment = alignment;
  auto range = [self.input textRangeFromPosition:self.input.beginningOfDocument
                                     toPosition:self.input.endOfDocument];
  if (range) [self.input setBaseWritingDirection:writing forRange:range];
  _projecting = wasProjecting;
}

- (void)write:(NSString*)value selection:(NSRange)range {
  _projecting = YES;
  if (self.input.markedTextRange) [self.input unmarkText];
  if (![self.text isEqualToString:value]) {
    if (_field) _field.text = value;
    else _area.text = value;
  }
  if (_direction >= 0) _directionPending = YES;
  [self updateTextDirection];
  selectRange(self.input, range, value.length);
  _pendingSelection = self.controlView.isFirstResponder ? NSMakeRange(NSNotFound, 0) : range;
  _composing = NO;
  _snapshot = NSMakeRange(NSNotFound, 0);
  _projecting = NO;
  [self refreshPlaceholder];
}

- (void)restore {
  const auto range = _snapshot.location == NSNotFound ? selection(self.input) : _snapshot;
  [self write:_committed selection:range];
}

- (void)changed {
  // A user callback may tear down the root and release its editor.
  __attribute__((objc_precise_lifetime)) LBUIKitEditor* keepAlive = self;
  [self refreshPlaceholder];
  if (_projecting) return;
  if (!_enabled || _readOnly) { [self restore]; [self notifyDisplayedEmpty]; return; }
  if (self.input.markedTextRange) { _composing = YES; [self notifyDisplayedEmpty]; return; }
  _composing = NO;
  [self updateTextDirection];
  void (^action)(int) = _action;
  if (![self.text isEqualToString:_committed] && action) action(4);
  // Validation can restore the snapshot or replace the root synchronously.
  [self notifyDisplayedEmpty];
  _snapshot = NSMakeRange(NSNotFound, 0);
}

- (void)selectionChanged {
  // Some IMEs finish marked text by changing selection rather than sending
  // a final editingChanged notification. The committed-value comparison
  // makes a subsequent notification harmless.
  if (!_projecting && _composing && !self.input.markedTextRange) [self changed];
}

- (BOOL)canChange {
  if (_projecting || !_enabled || _readOnly) return NO;
  _pendingSelection = NSMakeRange(NSNotFound, 0);
  if (!self.input.markedTextRange && !_composing) _snapshot = selection(self.input);
  return YES;
}

- (void)submit {
  __attribute__((objc_precise_lifetime)) LBUIKitEditor* keepAlive = self;
  if (!_projecting && _enabled && !self.input.markedTextRange && _action) {
    [self changed];
    void (^action)(int) = _action;
    if (action) action(5);
  }
}

- (BOOL)textField:(UITextField*)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString*)string {
  return [self canChange];
}
- (BOOL)textFieldShouldReturn:(UITextField*)field {
  if (field.markedTextRange) return YES;
  [self submit];
  return NO;
}
- (void)beginEditing {
  if (_pendingSelection.location == NSNotFound) return;
  const auto pending = _pendingSelection;
  _pendingSelection = NSMakeRange(NSNotFound, 0);
  _projecting = YES;
  selectRange(self.input, pending, self.text.length);
  _projecting = NO;
}
- (void)textFieldDidBeginEditing:(UITextField*)field { [self beginEditing]; }
- (void)textViewDidBeginEditing:(UITextView*)view { [self beginEditing]; }
- (void)textFieldDidChangeSelection:(UITextField*)field { [self selectionChanged]; }
- (void)textFieldDidEndEditing:(UITextField*)field { [self changed]; }
- (BOOL)textView:(UITextView*)view shouldChangeTextInRange:(NSRange)range replacementText:(NSString*)string {
  if (![self canChange]) return NO;
  if (!_acceptEnter && !view.markedTextRange && [string isEqualToString:@"\n"]) {
    [self submit];
    return NO;
  }
  return YES;
}
- (void)textViewDidChange:(UITextView*)view { [self changed]; }
- (void)textViewDidChangeSelection:(UITextView*)view { [self selectionChanged]; }
- (void)textViewDidEndEditing:(UITextView*)view { [self changed]; }

- (void)setSuggestionHost:(UIView*)host action:(void (^)(int))action {
  _suggestionHost = host;
  _suggestionAction = [action copy];
}

- (void)setForcedSuggestionPaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint {
  _suggestionPaint=paint;
  [_suggestionPicker setForcedChoicePaint:_suggestionPaint];
}

- (void)updateSuggestionButton {
  if (!_field) return;
  BOOL show = _suggestionCount && _enabled && !_readOnly && !_field.secureTextEntry;
  [_suggestionPicker setEnabled:show];
  _field.rightView = show ? _suggestionPicker.view : nil;
  _field.rightViewMode = show ? UITextFieldViewModeAlways : UITextFieldViewModeNever;
  if (show) {
    _suggestionPicker.view.frame = CGRectMake(0, 0, 36, 32);
    __weak LBUIKitDropdown* picker = _suggestionPicker;
    _field.showSuggestions = ^{ [picker.view sendActionsForControlEvents:UIControlEventPrimaryActionTriggered]; };
  } else _field.showSuggestions = nil;
}

// UITextField and UITextView are owned by this editor. UIColor tint is
// UIKit's public caret/selection accent; the OS retains ownership of
// the exact selection fill and selected glyph colors.
- (void)setForcedCaretTint:(UIColor*)tint {
  if(tint) {
    self.controlView.tintColor=tint;_forcedCaretTint=YES;
  } else if(_forcedCaretTint) {
    // These controls are created with inherited tint.
    self.controlView.tintColor=nil;_forcedCaretTint=NO;
  }
}

- (void)setEnabled:(BOOL)enabled {
  if (_enabled == enabled) return;
  _enabled = enabled;
  if (!enabled) {
    [self restore];
    [self.controlView resignFirstResponder];
  }
  _field.enabled = enabled;
  _area.editable = enabled && !_readOnly;
  _area.selectable = enabled;
  [self updateSuggestionButton];
}

- (void)setReadOnly:(BOOL)readOnly {
  if (_readOnly == readOnly) return;
  _readOnly = readOnly;
  if (readOnly) [self restore];
  _area.editable = _enabled && !readOnly;
  // A read-only field still supports native selection/copy but no keyboard.
  if (_field) {
    _field.inputView = readOnly ? [[UIView alloc] initWithFrame:CGRectZero] : nil;
    if (_field.isFirstResponder) [_field reloadInputViews];
  }
  [self updateSuggestionButton];
}

- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number {
  if (op == "suggestionsBegin") {
    if (!_field) throw std::logic_error("Datalist requires TextInput");
    if (!_suggestionPicker) {
      __weak LBUIKitEditor* weakSelf = self;
      _suggestionPicker = [[LBUIKitDropdown alloc] initWithHost:_suggestionHost action:^(int index) {
        LBUIKitEditor* editor = weakSelf;
        if (!editor || !editor->_enabled || editor->_readOnly || editor->_field.secureTextEntry ||
            editor->_field.markedTextRange) return;
        auto action = editor->_suggestionAction;
        if (action) action(index);
      }];
      [_suggestionPicker setSuggestionMode];
      [_suggestionPicker setForcedChoicePaint:_suggestionPaint];
    }
    [_suggestionPicker apply:"optionsBegin" data:std::string{} number:0];
  } else if (op == "suggestion") {
    _suggestionValue = data;
    _suggestionDisabled = number != 0;
  } else if (op == "suggestionLabel") {
    auto title = data.empty() || data == _suggestionValue ? _suggestionValue : _suggestionValue + " — " + data;
    [_suggestionPicker apply:"option" data:title number:_suggestionDisabled];
  } else if (op == "suggestionsCommit") {
    [_suggestionPicker apply:"optionsCommit" data:std::string{} number:-1];
    _suggestionCount = static_cast<NSUInteger>(number);
    [self updateSuggestionButton];
  } else if (op == "textValue" || op == "syncTextValue") {
    if (op == "syncTextValue" && self.input.markedTextRange) return;
    NSString* value = nsText(data);
    _committed = value;
    if (![self.text isEqualToString:value] || self.input.markedTextRange)
      [self write:value selection:NSMakeRange(value.length, 0)];
  } else if (op == "restoreTextValue" || op == "cancelComposition") {
    _committed = nsText(data);
    [self restore];
  } else if (op == "placeholder") {
    _field.placeholder = nsText(data);
    _placeholder.text = nsText(data);
    [self refreshPlaceholder];
  } else if (op == "readOnly") [self setReadOnly:number != 0];
  else if (op == "inputKind") {
    if (_field) {
      UIKeyboardType keyboard = UIKeyboardTypeDefault;
      if (data == "email") keyboard = UIKeyboardTypeEmailAddress;
      else if (data == "url") keyboard = UIKeyboardTypeURL;
      else if (data == "tel") keyboard = UIKeyboardTypePhonePad;
      else if (data == "date" || data == "time" || data == "month" || data == "week"
          || data == "datetime-local") keyboard = UIKeyboardTypeNumbersAndPunctuation;
      UIReturnKeyType returnKey = data == "search" ? UIReturnKeySearch : UIReturnKeyDefault;
      if (_field.keyboardType != keyboard || _field.returnKeyType != returnKey) {
        _field.keyboardType = keyboard;
        _field.returnKeyType = returnKey;
        if (_field.isFirstResponder) [_field reloadInputViews];
      }
      _field.clearButtonMode = data == "search" ? UITextFieldViewModeWhileEditing : UITextFieldViewModeNever;
    }
  } else if (op == "required") {
    // Required checking is owned by the shared committed-value model.
  } else if (op == "password") {
    if (_area && number != 0) throw std::invalid_argument("Password masking is not supported for UIKit TextArea");
    if (_field && _field.secureTextEntry != (number != 0)) {
      const auto range = selection(self.input);
      _projecting = YES;
      _field.secureTextEntry = number != 0;
      _projecting = NO;
      [self write:_committed selection:range];
      [self updateSuggestionButton];
    }
  } else if (op == "wrap") {
    if (_area && (!_wrapConfigured || _wrap != (number != 0))) {
      _wrapConfigured = YES;
      _wrap = number != 0;
      _area.textContainer.widthTracksTextView = NO;
      _area.textContainer.size = CGSizeMake(_wrap
        ? std::max<CGFloat>(1, _area.bounds.size.width - _area.textContainerInset.left - _area.textContainerInset.right)
        : CGFLOAT_MAX, CGFLOAT_MAX);
      _area.textContainer.widthTracksTextView = _wrap;
      _area.alwaysBounceHorizontal = !_wrap;
    }
  } else if (op == "acceptTab") _area.acceptsTab = number != 0;
  else if (op == "acceptEnter") _acceptEnter = number != 0;
  else if (op == "selection") {
    const auto anchor = selectionOffset(self.text, std::stoull(data));
    const auto caret = selectionOffset(self.text, static_cast<std::size_t>(number));
    _projecting = YES;
    const auto range = NSMakeRange(std::min(anchor, caret), std::max(anchor, caret) - std::min(anchor, caret));
    selectRange(self.input, range, self.text.length);
    _pendingSelection = self.controlView.isFirstResponder ? NSMakeRange(NSNotFound, 0) : range;
    _projecting = NO;
  } else throw std::logic_error("Unsupported UIKit editor operation");
}

- (void)disconnect {
  _action = nil;
  _displayedEmptyAction = nil;
  _suggestionAction = nil;
  [_suggestionPicker disconnect];
  _field.showSuggestions = nil;
  _area.submitAction = nil;
  _field.delegate = nil;
  _area.delegate = nil;
  [self.controlView resignFirstResponder];
}
@end
