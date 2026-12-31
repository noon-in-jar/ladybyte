#import "appkit_editor.h"
#import "appkit_dropdown.h"
#import <objc/runtime.h>
#include "field_editor_paint.h"

#include <algorithm>
#include <stdexcept>

namespace {
  NSString* nsText(std::string_view value) {
    if (value.contains('\0')) {
      throw std::invalid_argument("Invalid AppKit text");
    }
    NSString* text = [[NSString alloc] initWithBytes:value.data()
                                              length:value.size()
                                            encoding:NSUTF8StringEncoding];
    if (!text) {
      throw std::invalid_argument("Invalid AppKit UTF-8");
    }
    return text;
  }

  NSUInteger offset(NSString* text, std::size_t byte) {
    __block std::size_t used = 0;
    __block NSUInteger result = 0;
    [text enumerateSubstringsInRange:NSMakeRange(0, text.length)
                             options:NSStringEnumerationByComposedCharacterSequences
                          usingBlock:^(NSString* segment, NSRange range, NSRange, BOOL* stop) {
                            auto n = [segment lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
                            if (n > byte - used) {
                              *stop = YES;
                              return;
                            }
                            used += n;
                            result = NSMaxRange(range);
                          }];
    return result;
  }

  NSRange clampSelection(NSRange range, NSUInteger length) {
    if (range.location == NSNotFound) {
      return NSMakeRange(length, 0);
    }
    range.location = std::min(range.location, length);
    range.length = std::min(range.length, length - range.location);
    return range;
  }
}  // namespace

// A lease belongs to the actual shared NSTextView, not the widget or the
// window. Only color channels are retained; no input text or selection
// ranges are copied. The owner is weak so the editor never retains a field.
@interface LBFieldPaintLease : NSObject
@property(nonatomic,weak) NSTextField* owner;
@property(nonatomic,strong) NSColor* originalCaret;
@property(nonatomic,strong) NSColor* originalSelection;
@property(nonatomic,strong) NSColor* originalInk;
@property(nonatomic,strong) NSColor* appliedCaret;
@property(nonatomic,strong) NSColor* appliedSelection;
@property(nonatomic,strong) NSColor* appliedInk;
@end
@implementation LBFieldPaintLease
@end

namespace {
  using namespace ladybyte::ui::appkit_detail;
  char fieldPaintLeaseKey;
  std::uintptr_t paintIdentity(id view) {
    return reinterpret_cast<std::uintptr_t>((__bridge void*)view);
  }
  bool samePaint(NSColor* a,NSColor* b) { return a==b||[a isEqual:b]; }
  LBFieldPaintLease* fieldPaintLease(NSTextView* editor) {
    return editor?(LBFieldPaintLease*)objc_getAssociatedObject(editor,&fieldPaintLeaseKey):nil;
  }
  void setFieldPaintAttribute(NSMutableDictionary<NSString*,id>* attrs,NSString* key,NSColor* value) {
    if(value)attrs[key]=value;else [attrs removeObjectForKey:key];
  }
  void restoreLease(NSTextView* editor,LBFieldPaintLease* lease) {
    if(!editor||fieldPaintLease(editor)!=lease)return;
    // Preserve other attributes, and don't overwrite a channel AppKit has
    // already reset. This is safe even if a stale lease is being retired
    // immediately before a newly confirmed owner's capture.
    NSMutableDictionary<NSString*,id>* attrs=[editor.selectedTextAttributes mutableCopy] ?: [NSMutableDictionary dictionary];
    if(restoreFieldEditorPaint(true,samePaint(attrs[NSBackgroundColorAttributeName],lease.appliedSelection)))
      setFieldPaintAttribute(attrs,NSBackgroundColorAttributeName,lease.originalSelection);
    if(restoreFieldEditorPaint(true,samePaint(attrs[NSForegroundColorAttributeName],lease.appliedInk)))
      setFieldPaintAttribute(attrs,NSForegroundColorAttributeName,lease.originalInk);
    if(![attrs isEqual:editor.selectedTextAttributes])editor.selectedTextAttributes=attrs;
    if(restoreFieldEditorPaint(true,samePaint(editor.insertionPointColor,lease.appliedCaret)))
      editor.insertionPointColor=lease.originalCaret;
    objc_setAssociatedObject(editor,&fieldPaintLeaseKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [editor setNeedsDisplay:YES];
  }
  void releaseFieldPaint(NSTextField* owner,NSTextView* editor) {
    auto* lease=fieldPaintLease(editor);
    if(lease&&ownsFieldEditorPaint(paintIdentity(owner),paintIdentity(lease.owner)))restoreLease(editor,lease);
  }
  bool applyFieldPaint(NSTextField* owner,NSTextView* editor,NSColor* caret,NSColor* selection,NSColor* ink) {
    if(!owner||!editor||owner.currentEditor!=editor||owner.window.firstResponder!=editor||!editor.isFieldEditor)
      return false;
    auto* lease=fieldPaintLease(editor);
    if(lease&&!ownsFieldEditorPaint(paintIdentity(owner),paintIdentity(lease.owner))) {
      restoreLease(editor,lease);lease=nil;
    }
    NSMutableDictionary<NSString*,id>* attrs=[editor.selectedTextAttributes mutableCopy] ?: [NSMutableDictionary dictionary];
    if(!lease) {
      lease=[[LBFieldPaintLease alloc]init];lease.owner=owner;
      lease.originalCaret=editor.insertionPointColor;
      lease.originalSelection=attrs[NSBackgroundColorAttributeName];
      lease.originalInk=attrs[NSForegroundColorAttributeName];
      objc_setAssociatedObject(editor,&fieldPaintLeaseKey,lease,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    } else {
      // If the platform updated its defaults during this session, capture
      // the new baseline before reapplying a changed palette.
      if(!samePaint(editor.insertionPointColor,lease.appliedCaret))lease.originalCaret=editor.insertionPointColor;
      if(!samePaint(attrs[NSBackgroundColorAttributeName],lease.appliedSelection))lease.originalSelection=attrs[NSBackgroundColorAttributeName];
      if(!samePaint(attrs[NSForegroundColorAttributeName],lease.appliedInk))lease.originalInk=attrs[NSForegroundColorAttributeName];
    }
    lease.appliedCaret=caret;lease.appliedSelection=selection;lease.appliedInk=ink;
    setFieldPaintAttribute(attrs,NSBackgroundColorAttributeName,selection);
    setFieldPaintAttribute(attrs,NSForegroundColorAttributeName,ink);
    if(![attrs isEqual:editor.selectedTextAttributes])editor.selectedTextAttributes=attrs;
    if(!samePaint(editor.insertionPointColor,caret))editor.insertionPointColor=caret;
    [editor setNeedsDisplay:YES];
    return true;
  }
}

@interface LBMacTextView : NSTextView
@property (nonatomic, copy) NSString* hint;
@property (nonatomic, strong) NSColor* hintColor;
@property (nonatomic, copy) void (^submitAction)(void);
@end
@implementation LBMacTextView

- (void)drawRect:(NSRect)dirty {
  [super drawRect:dirty];
  if (self.string.length || !self.hint.length) {
    return;
  }
  auto inset = self.textContainerInset;
  CGFloat x = inset.width + self.textContainer.lineFragmentPadding;
  [self.hint drawInRect:NSMakeRect(x,
                          inset.height,
                          std::max<CGFloat>(0, self.bounds.size.width - 2 * x),
                          std::max<CGFloat>(0, self.bounds.size.height - inset.height))
         withAttributes:@{
           NSFontAttributeName: self.font ?: [NSFont systemFontOfSize:NSFont.systemFontSize],
           NSForegroundColorAttributeName: self.hintColor ?: NSColor.placeholderTextColor
         }];
}

- (void)keyDown:(NSEvent*)event {
  __attribute__((objc_precise_lifetime)) LBMacTextView* keepAlive = self;
  if (!self.hasMarkedText && self.submitAction
    && (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl))
    && ([event.charactersIgnoringModifiers isEqualToString:@"\r"] ||
      [event.charactersIgnoringModifiers isEqualToString:@"\n"])) {
    self.submitAction();
    return;
  }
  [super keyDown:event];
}

@end

@implementation LBMacEditor {
  NSView* _view;
  NSTextField* _field;
  LBMacDropdown* _suggestionPicker;
  std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint> _suggestionPaint;
  void (^_suggestionAction)(int);
  NSUInteger _suggestionCount;
  std::string _suggestionValue;
  bool _suggestionDisabled;
  LBMacTextView* _area;
  NSScrollView* _scroll;
  NSString* _committed;
  NSString* _placeholder;
  NSFont* _font;
  NSColor* _color;
  NSColor* _placeholderColor;
  NSDictionary<NSString*,id>* _originalSelectionAttributes;
  NSColor* _originalCaretColor;
  BOOL _forcedEditorPaint;
  NSColor* _requestedCaret;
  NSColor* _requestedSelection;
  NSColor* _requestedInk;
  __weak NSTextView* _leasedFieldEditor;
  ladybyte::ui::appkit_detail::FieldEditorPaintSession _fieldPaintSession;
  NSRange _snapshot, _pending;
  BOOL _enabled, _readOnly, _password, _acceptTab, _acceptEnter, _projecting, _composing;
  NSInteger _direction;
  BOOL _directionPending;
  void (^_action)(int);
  void (^_displayedEmptyAction)(BOOL);
  id _selectionObserver;
}

- (instancetype)initWithMultiline:(BOOL)multiline action:(void (^)(int))action {
  if (!(self = [super init])) {
    return nil;
  }
  _action = [action copy];
  _direction = -1;
  _committed = @"";
  _placeholder = @"";
  _enabled = YES;
  _acceptEnter = multiline;
  _snapshot = _pending = NSMakeRange(NSNotFound, 0);
  _view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 180, multiline ? 100 : 24)];
  if (multiline) {
    _scroll = [[NSScrollView alloc] initWithFrame:_view.bounds];
    _scroll.hasVerticalScroller = YES;
    _scroll.autohidesScrollers = YES;
    _scroll.automaticallyAdjustsContentInsets = NO;
    _scroll.borderType = NSBezelBorder;
    _scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _area = [[LBMacTextView alloc] initWithFrame:NSMakeRect(0, 0, 180, 100)];
    _area.richText = NO;
    _area.allowsUndo = YES;
    _area.verticallyResizable = YES;
    _area.horizontallyResizable = NO;
    _area.minSize = NSMakeSize(0, 0);
    _area.maxSize = NSMakeSize(10000000.0, 10000000.0);
    _area.autoresizingMask = NSViewWidthSizable;
    _area.textContainer.widthTracksTextView = YES;
    _area.textContainerInset = NSMakeSize(4, 4);
    _area.font = [NSFont systemFontOfSize:NSFont.systemFontSize];
    _area.delegate = self;
    _scroll.documentView = _area;
    [_view addSubview:_scroll];
    __weak LBMacEditor* weakSelf = self;
    _area.submitAction = ^{
      [weakSelf submit];
    };
  } else {
    [self replaceField:NO];
  }
  __weak LBMacEditor* weakSelf = self;
  _selectionObserver = [NSNotificationCenter.defaultCenter
    addObserverForName:NSTextViewDidChangeSelectionNotification
                object:nil
                 queue:nil
            usingBlock:^(NSNotification* note) {
              LBMacEditor* editor = weakSelf;
              if (editor && note.object == [editor editingView]) {
                [editor selectionChanged];
              }
            }];
  return self;
}

- (NSView*)view {
  return _view;
}

- (NSView*)controlView {
  return _area ? (NSView*)_area : _field;
}

- (NSFont*)defaultFont {
  return [NSFont systemFontOfSize:NSFont.systemFontSize];
}

- (NSColor*)defaultColor {
  return NSColor.textColor;
}

- (NSSize)preferredSize {
  if (_area) {
    return NSMakeSize(180, 100);
  }
  NSSize size = _field.intrinsicContentSize;
  return NSMakeSize(std::max<CGFloat>(150, size.width), std::max<CGFloat>(22, size.height));
}

- (NSTextView*)editingView {
  if (_area) {
    return _area;
  }
  NSText* editor = _field.currentEditor;
  return [editor isKindOfClass:NSTextView.class] ? (NSTextView*)editor : nil;
}

- (NSString*)text {
  NSTextView* editor = [self editingView];
  return editor ? editor.string : _field.stringValue ?: @"";
}

- (BOOL)displayedValueEmpty { return self.text.length == 0; }
- (void)setDisplayedEmptyAction:(void (^)(BOOL))action {
  _displayedEmptyAction = [action copy];
}
- (void)notifyDisplayedEmpty {
  if (_displayedEmptyAction) _displayedEmptyAction(self.displayedValueEmpty);
}

- (std::string)readText {
  NSData* bytes = [[self text] dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if (!bytes) {
    throw std::invalid_argument("Invalid AppKit editor UTF-8");
  }
  if (!bytes.length) {
    return {};
  }
  return std::string(static_cast<const char*>(bytes.bytes), bytes.length);
}

- (BOOL)canEdit {
  return _enabled && !_readOnly;
}

- (NSRange)selection {
  NSTextView* editor = [self editingView];
  return editor ? editor.selectedRange : _pending;
}

- (void)selectRange:(NSRange)range {
  range = clampSelection(range, [self text].length);
  NSTextView* editor = [self editingView];
  if (editor) {
    editor.selectedRange = range;
  } else {
    _pending = range;
  }
}

- (void)selectionChanged {
  if (_projecting) {
    return;
  }
  if (_composing && ![self editingView].hasMarkedText) {
    [self changed];
    return;
  }
  if ([[self text] isEqualToString:_committed]) {
    _snapshot = [self selection];
  }
}

- (void)setTextDirection:(NSInteger)direction {
  if (_direction == direction) return;
  _direction = direction;
  _directionPending = YES;
  [self updateTextDirection];
}

- (void)updateTextDirection {
  NSTextView* editor = [self editingView];
  if (!_directionPending || editor.hasMarkedText) return;
  _directionPending = NO;
  const auto alignment = _direction < 0 ? NSTextAlignmentNatural
    : _direction == 1 ? NSTextAlignmentRight : NSTextAlignmentLeft;
  const auto writing = _direction < 0 ? NSWritingDirectionNatural
    : _direction == 1 ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
  BOOL wasProjecting = _projecting;
  _projecting = YES;
  _field.alignment = alignment;
  _field.baseWritingDirection = writing;
  editor.alignment = alignment;
  if (editor) [editor setBaseWritingDirection:writing range:NSMakeRange(0,editor.string.length)];
  _projecting = wasProjecting;
}

- (void)write:(NSString*)value selection:(NSRange)range {
  _projecting = YES;
  _composing = NO;
  NSTextView* editor = [self editingView];
  if (editor && editor.hasMarkedText) {
    [editor unmarkText];
  }
  if (editor && ![editor.string isEqualToString:value]) {
    editor.string = value;
  }
  if (_field && ![_field.stringValue isEqualToString:value]) {
    _field.stringValue = value;
  }
  if (_area && ![_area.string isEqualToString:value]) {
    _area.string = value;
  }
  _committed = value;
  if (_direction >= 0) _directionPending = YES;
  [self updateTextDirection];
  [self selectRange:range];
  _snapshot = [self selection];
  _projecting = NO;
  [_area setNeedsDisplay:YES];
}

- (void)setSuggestionAction:(void (^)(int))action {
  _suggestionAction = [action copy];
}

- (void)setForcedSuggestionPaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint {
  _suggestionPaint=paint;
  [_suggestionPicker setForcedChoicePaint:_suggestionPaint];
}

- (void)updateSuggestionButton {
  if (!_field) return;
  BOOL show = _suggestionCount && [self canEdit] && !_password;
  [_suggestionPicker setEnabled:show];
  auto frame = _view.bounds;
  if (show) {
    NSButton* button = _suggestionPicker.view;
    if (button.superview != _view) [_view addSubview:button];
    CGFloat width = std::min<CGFloat>(32, frame.size.width);
    button.frame = NSMakeRect(frame.size.width - width, 0, width, frame.size.height);
    button.autoresizingMask = NSViewMinXMargin | NSViewHeightSizable;
    frame.size.width = std::max<CGFloat>(0, frame.size.width - width);
  } else [_suggestionPicker.view removeFromSuperview];
  _field.frame = frame;
}

- (void)releaseSharedFieldPaint {
  NSTextView* editor=_leasedFieldEditor;
  if(editor)releaseFieldPaint(_field,editor);
  _leasedFieldEditor=nil;
}

- (void)endSharedFieldPaint {
  NSTextView* editor=[self editingView] ?: _leasedFieldEditor;
  if(!_area)_fieldPaintSession.end(paintIdentity(_field),paintIdentity(editor));
  [self releaseSharedFieldPaint];
}

- (void)refreshSharedFieldPaint {
  if(_area)return;
  NSTextView* editor=[self editingView];
  const bool confirmed=editor&&_field.currentEditor==editor&&_field.window.firstResponder==editor&&editor.isFieldEditor;
  const bool eligible=_fieldPaintSession.canPaint(paintIdentity(_field),paintIdentity(editor),confirmed,_enabled);
  if(!eligible||!_requestedCaret||!_requestedSelection||!_requestedInk) {
    [self releaseSharedFieldPaint];return;
  }
  if(_leasedFieldEditor&&_leasedFieldEditor!=editor)[self releaseSharedFieldPaint];
  if(applyFieldPaint(_field,editor,_requestedCaret,_requestedSelection,_requestedInk))
    _leasedFieldEditor=editor;
  else [self releaseSharedFieldPaint];
}

- (void)replaceField:(BOOL)secure {
  BOOL focused = _field.currentEditor != nil;
  NSRange range = [self selection];
  _projecting = YES;
  [self endSharedFieldPaint];
  _field.delegate = nil;
  if (focused) {
    [_field.window makeFirstResponder:nil];
  }
  [_field removeFromSuperview];
  _field = secure ? [[NSSecureTextField alloc] initWithFrame:_view.bounds]
                  : [[NSTextField alloc] initWithFrame:_view.bounds];
  _field.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  _field.bezeled = YES;
  _field.bordered = YES;
  _field.editable = [self canEdit];
  _field.selectable = YES;
  _field.enabled = _enabled;
  _field.stringValue = _committed;
  _field.delegate = self;
  [_view addSubview:_field];
  [self updateSuggestionButton];
  [self styleFont:_font color:_color placeholderColor:_placeholderColor];
  _directionPending = YES;
  [self updateTextDirection];
  if (focused && _enabled) {
    [_field.window makeFirstResponder:_field];
    [self selectRange:range];
  } else {
    _pending = range;
  }
  _projecting = NO;
  [self refreshSharedFieldPaint];
}

- (void)styleFont:(NSFont*)font color:(NSColor*)color placeholderColor:(NSColor*)placeholder {
  _font = font;
  _color = color;
  _placeholderColor = placeholder;
  if (_area) {
    _area.font = font ?: self.defaultFont;
    _area.textColor = color ?: self.defaultColor;
    _area.hintColor = placeholder;
    [_area setNeedsDisplay:YES];
  } else {
    _field.font = font ?: self.defaultFont;
    _field.textColor = color ?: self.defaultColor;
    if (placeholder) {
      _field.placeholderAttributedString =
        [[NSAttributedString alloc] initWithString:_placeholder
                                        attributes:@{NSForegroundColorAttributeName: placeholder}];
    } else {
      _field.placeholderString = _placeholder;
    }
  }
}

// Multiline uses its own native text view; single-line palette is a
// lease on the currently confirmed shared field editor.
- (void)setForcedCaret:(NSColor*)caret selection:(NSColor*)selection ink:(NSColor*)ink {
  if(!_area) {
    _requestedCaret=caret;_requestedSelection=selection;_requestedInk=ink;
    [self refreshSharedFieldPaint];return;
  }
  if(caret&&selection&&ink) {
    if(!_forcedEditorPaint) {
      _originalSelectionAttributes=[_area.selectedTextAttributes copy];
      _originalCaretColor=_area.insertionPointColor;
      _forcedEditorPaint=YES;
    }
    NSMutableDictionary<NSString*,id>* attributes=[_originalSelectionAttributes mutableCopy] ?: [NSMutableDictionary dictionary];
    attributes[NSBackgroundColorAttributeName]=selection;
    attributes[NSForegroundColorAttributeName]=ink;
    _area.selectedTextAttributes=attributes;
    _area.insertionPointColor=caret;
    [_area setNeedsDisplay:YES];
  } else if(_forcedEditorPaint) {
    _area.selectedTextAttributes=_originalSelectionAttributes ?: @{};
    _area.insertionPointColor=_originalCaretColor;
    _originalSelectionAttributes=nil;_originalCaretColor=nil;_forcedEditorPaint=NO;
    [_area setNeedsDisplay:YES];
  }
}

- (void)setEnabled:(BOOL)enabled {
  if (_enabled == enabled) {
    return;
  }
  if(!enabled)[self endSharedFieldPaint];
  _enabled = enabled;
  _field.enabled = enabled;
  _field.editable = [self canEdit];
  _area.editable = [self canEdit];
  _area.selectable = enabled;
  [self updateSuggestionButton];
  if (!enabled) {
    [self write:_committed selection:_snapshot];
    if ([self editingView] && self.controlView.window.firstResponder == [self editingView]) {
      [self.controlView.window makeFirstResponder:nil];
    }
  } else [self refreshSharedFieldPaint];
}

- (void)changed {
  if (_projecting) {
    return;
  }
  if ([self editingView].hasMarkedText) {
    _composing = YES;
    [_area setNeedsDisplay:YES];
    [self notifyDisplayedEmpty];
    return;
  }
  _composing = NO;
  [self updateTextDirection];
  [_area setNeedsDisplay:YES];
  if (![self canEdit]) {
    [self write:_committed selection:_snapshot];
    [self notifyDisplayedEmpty];
    return;
  }
  __attribute__((objc_precise_lifetime)) LBMacEditor* keepAlive = self;
  auto action = _action;
  if (action) {
    action(4);
  }
  [self notifyDisplayedEmpty];
}

- (void)submit {
  if (_projecting || ![self canEdit] || [self editingView].hasMarkedText) {
    return;
  }
  __attribute__((objc_precise_lifetime)) LBMacEditor* keepAlive = self;
  [self changed];
  auto action = _action;
  if (action) {
    action(5);
  }
}

- (void)controlTextDidBeginEditing:(NSNotification*)note {
  if(note.object==_field) {
    // NSFieldEditor is supplied by the native delegate notification, but
    // verify it against the current editor rather than assuming ownership.
    NSTextView* editor=[self editingView];
    if(editor&&(!note.userInfo[@"NSFieldEditor"]||note.userInfo[@"NSFieldEditor"]==editor)) {
      _fieldPaintSession.begin(paintIdentity(_field),paintIdentity(editor));
      [self refreshSharedFieldPaint];
    }
  }
  _directionPending = YES;
  [self updateTextDirection];
  if (_pending.location != NSNotFound) {
    auto range = _pending;
    _pending = NSMakeRange(NSNotFound, 0);
    [self selectRange:range];
  }
  [self selectionChanged];
}

- (void)controlTextDidChange:(NSNotification*)note {
  // A genuine edit after an attempted end confirms editing has continued.
  if(note.object==_field&&!_projecting) {
    NSTextView* editor=[self editingView];
    if(editor&&_field.window.firstResponder==editor) {
      _fieldPaintSession.begin(paintIdentity(_field),paintIdentity(editor));
      [self refreshSharedFieldPaint];
    }
  }
  [self changed];
}

- (BOOL)control:(NSControl*)control textShouldEndEditing:(NSText*)editor {
  // Called before AppKit relinquishes the shared editor. Do not retain our
  // palette while native validation/commit or a focus handoff runs.
  if(control==_field) {
    _fieldPaintSession.end(paintIdentity(_field),paintIdentity(editor));
    [self releaseSharedFieldPaint];
  }
  return YES;
}

- (void)controlTextDidEndEditing:(NSNotification*)note {
  if(note.object==_field)[self endSharedFieldPaint];
  [self changed];
}

- (BOOL)control:(NSControl*)control textView:(NSTextView*)editor doCommandBySelector:(SEL)command {
  if (editor.hasMarkedText) {
    return NO;
  }
  if (command == @selector(moveDown:) && _suggestionCount && [self canEdit] && !_password) {
    [_suggestionPicker toggle];
    return YES;
  }
  if (command == @selector(insertNewline:)) {
    [self submit];
    return YES;
  }
  return NO;
}

- (BOOL)textView:(NSTextView*)editor
  shouldChangeTextInRange:(NSRange)range
        replacementString:(NSString*)replacement {
  if (![self canEdit]) {
    return NO;
  }
  if (![editor hasMarkedText] && [[self text] isEqualToString:_committed]) {
    _snapshot = editor.selectedRange;
  }
  return YES;
}

- (void)textDidChange:(NSNotification*)note {
  [self changed];
}

- (void)textDidEndEditing:(NSNotification*)note {
  [self changed];
}

- (BOOL)textView:(NSTextView*)editor doCommandBySelector:(SEL)command {
  if (editor.hasMarkedText) {
    return NO;
  }
  if (command == @selector(insertNewline:) && !_acceptEnter) {
    [self submit];
    return YES;
  }
  if (command == @selector(insertTab:) && !_acceptTab) {
    [editor.window selectNextKeyView:editor];
    return YES;
  }
  if (command == @selector(insertBacktab:)) {
    [editor.window selectPreviousKeyView:editor];
    return YES;
  }
  return NO;
}

- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number {
  if (op == "suggestionsBegin") {
    if (!_field) throw std::logic_error("Datalist requires TextInput");
    if (!_suggestionPicker) {
      __weak LBMacEditor* weakSelf = self;
      _suggestionPicker = [[LBMacDropdown alloc] initWithAction:^(int index) {
        LBMacEditor* editor = weakSelf;
        if (!editor || ![editor canEdit] || editor->_password || [editor editingView].hasMarkedText) return;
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
  } else if (op == "textValue") {
    [self write:nsText(data) selection:NSMakeRange(NSNotFound, 0)];
  } else if (op == "syncTextValue") {
    NSString* value = nsText(data);
    if ([self editingView].hasMarkedText) {
      return;
    }
    if ([[self text] isEqualToString:value]) {
      _committed = value;
      _snapshot = [self selection];
    } else {
      [self write:value selection:[self selection]];
    }
  } else if (op == "restoreTextValue" || op == "cancelComposition") {
    [self write:nsText(data) selection:_snapshot];
  } else if (op == "placeholder") {
    _placeholder = nsText(data);
    _area.hint = _placeholder;
    [self styleFont:_font color:_color placeholderColor:_placeholderColor];
  } else if (op == "readOnly") {
    _readOnly = number != 0;
    _field.editable = [self canEdit];
    _area.editable = [self canEdit];
    [self updateSuggestionButton];
    [self refreshSharedFieldPaint];
  } else if (op == "inputKind" || op == "required") {
    // AppKit's native field retains editable ISO drafts; shared C++ validates submission.
  } else if (op == "password") {
    if (!_area && _password != (number != 0)) {
      _password = number != 0;
      [self replaceField:_password];
    }
  } else if (op == "wrap") {
    if (_area) {
      BOOL wrap = number != 0;
      _area.horizontallyResizable = !wrap;
      _scroll.hasHorizontalScroller = !wrap;
      _area.textContainer.widthTracksTextView = wrap;
      _area.textContainer.size =
        NSMakeSize(wrap ? std::max<CGFloat>(1, _scroll.contentSize.width) : 10000000.0, 10000000.0);
      _area.autoresizingMask = wrap ? NSViewWidthSizable : NSViewNotSizable;
      if (wrap) {
        [_area setFrameSize:NSMakeSize(_scroll.contentSize.width, _area.frame.size.height)];
      }
    }
  } else if (op == "acceptTab") {
    _acceptTab = number != 0;
  } else if (op == "acceptEnter") {
    _acceptEnter = number != 0;
  } else if (op == "selection") {
    auto a = offset([self text], std::stoull(data)),
         b = offset([self text], static_cast<std::size_t>(number));
    [self selectRange:NSMakeRange(std::min(a, b), std::max(a, b) - std::min(a, b))];
    _snapshot = [self selection];
  } else {
    throw std::logic_error("Unsupported AppKit editor operation");
  }
}

- (void)disconnect {
  [self endSharedFieldPaint];
  _requestedCaret=nil;_requestedSelection=nil;_requestedInk=nil;
  _action = nil;
  _displayedEmptyAction = nil;
  _suggestionAction = nil;
  [_suggestionPicker disconnect];
  _area.submitAction = nil;
  _field.delegate = nil;
  _area.delegate = nil;
  if (_selectionObserver) {
    [NSNotificationCenter.defaultCenter removeObserver:_selectionObserver];
  }
  _selectionObserver = nil;
  if ([self editingView] && self.controlView.window.firstResponder == [self editingView]) {
    [self.controlView.window makeFirstResponder:nil];
  }
}

- (void)dealloc {
  [self releaseSharedFieldPaint];
  if (_selectionObserver) {
    [NSNotificationCenter.defaultCenter removeObserver:_selectionObserver];
  }
}

@end
