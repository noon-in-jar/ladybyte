#import "uikit_dropdown.h"
#import "uikit_host.h"
#include "picker_projection.h"
#import "uikit_style.h"

#include <limits>

using namespace ladybyte::ui::ios_detail;

namespace {
  NSString* labelText(std::string_view label) {
    NSString* value = [[NSString alloc] initWithBytes:label.data() length:label.size()
                                            encoding:NSUTF8StringEncoding];
    if (!value) throw std::invalid_argument("Invalid UIKit selection label");
    return value;
  }

  PickerRect rect(CGRect value) {
    return {value.origin.x, value.origin.y, value.size.width, value.size.height};
  }

  UIKeyCommand* command(NSString* input, SEL action) {
    UIKeyCommand* key = [UIKeyCommand keyCommandWithInput:input modifierFlags:0 action:action];
    key.wantsPriorityOverSystemBehavior = YES;
    return key;
  }
}

// The overlay is a sibling of the application root, never an arranged
// subview of a panel. Only the table and an outside-tap target are mounted.
@interface LBPickerOverlay : UIView
@property(nonatomic, strong) UIControl* backdrop;
@property(nonatomic, copy) void (^onLayout)(void);
@property(nonatomic, copy) void (^onCommand)(int);
@end
@implementation LBPickerOverlay
- (void)layoutSubviews {
  [super layoutSubviews];
  self.backdrop.frame = self.bounds;
  if (self.onLayout) self.onLayout();
}
- (BOOL)canBecomeFirstResponder { return YES; }
- (NSArray<UIKeyCommand*>*)keyCommands {
  return @[
    command(UIKeyInputUpArrow, @selector(up:)), command(UIKeyInputDownArrow, @selector(down:)),
    command(UIKeyInputHome, @selector(first:)), command(UIKeyInputEnd, @selector(last:)),
    command(@"\r", @selector(commit:)), command(@" ", @selector(commit:)),
    command(UIKeyInputEscape, @selector(cancel:))
  ];
}
- (void)up:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(-1); }
- (void)down:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(1); }
- (void)first:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(-2); }
- (void)last:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(2); }
- (void)commit:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(0); }
- (void)cancel:(UIKeyCommand*)key { if (self.onCommand) self.onCommand(3); }
- (BOOL)accessibilityPerformEscape { [self cancel:nil]; return YES; }
@end

// Keep the native table cell and its reuse contract. Only the public
// background/content paint is replaced while a complete palette exists.
@interface LBPickerCell : UITableViewCell
- (void)applyForcedPaint:(const std::optional<ForcedChoicePaint::Row>&)paint;
@end
@implementation LBPickerCell {
  UIBackgroundConfiguration* _originalBackground;
  BOOL _originalContentUpdates,_originalBackgroundUpdates,_forcedPaint;
}
- (void)applyForcedPaint:(const std::optional<ForcedChoicePaint::Row>&)paint {
  if(paint) {
    if(!_forcedPaint) {
      _originalBackground=[self.backgroundConfiguration copy];
      _originalContentUpdates=self.automaticallyUpdatesContentConfiguration;
      _originalBackgroundUpdates=self.automaticallyUpdatesBackgroundConfiguration;
      _forcedPaint=YES;
    }
    self.automaticallyUpdatesContentConfiguration=NO;
    self.automaticallyUpdatesBackgroundConfiguration=NO;
    auto* config=[UIBackgroundConfiguration clearConfiguration];
    config.backgroundColor=uiColor(paint->background);
    self.backgroundConfiguration=config;
    self.tintColor=uiColor(paint->foreground); // native selected checkmark
  } else if(_forcedPaint) {
    self.backgroundConfiguration=_originalBackground;
    self.automaticallyUpdatesContentConfiguration=_originalContentUpdates;
    self.automaticallyUpdatesBackgroundConfiguration=_originalBackgroundUpdates;
    self.tintColor=nil; // cells inherit the native tint before palette injection
    _originalBackground=nil;_forcedPaint=NO;
  }
}
@end

// The single-scene portable host has at most one active dropdown. Weak
// ownership avoids retaining old widget trees or the scene.
static __weak LBUIKitDropdown* activePicker;

@implementation LBUIKitDropdown {
  __weak UIView* _host;
  UIButton* _button;
  LBPickerOverlay* _overlay;
  UITableView* _table;
  PickerProjection _projection;
  int _highlight;
  NSInteger _pressedRow;
  std::optional<ForcedChoicePaint> _forcedChoice;
  UIColor* _nativeTableBackground;
  UIColor* _nativeSeparatorColor;
  BOOL _enabled, _suggestionMode;
  void (^_action)(int);
  void (^_openAction)(BOOL);
}

- (instancetype)initWithHost:(UIView*)host action:(void (^)(int))action {
  if (!(self = [super init])) return nil;
  _host = host;
  _action = [action copy];
  _enabled = YES;
  _highlight = -1;_pressedRow=-1;
  _button = [UIButton buttonWithType:UIButtonTypeSystem];
  UIButtonConfiguration* configuration = [UIButtonConfiguration borderedButtonConfiguration];
  configuration.image = [UIImage systemImageNamed:@"chevron.down"];
  configuration.imagePlacement = NSDirectionalRectEdgeTrailing;
  configuration.imagePadding = 8;
  configuration.titleLineBreakMode = NSLineBreakByTruncatingTail;
  _button.configuration = configuration;
  _button.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeading;
  _button.accessibilityLabel = @"Select";
  __weak LBUIKitDropdown* weakSelf = self;
  [_button addAction:[UIAction actionWithHandler:^(UIAction*) {
    LBUIKitDropdown* picker = weakSelf;
    [picker toggle];
  }] forControlEvents:UIControlEventPrimaryActionTriggered];
  [self refreshTitle];
  return self;
}
- (UIButton*)view { return _button; }
- (BOOL)isOpen { return _overlay != nil && _overlay.superview != nil; }
- (UIView*)host { return _host; }

- (void)refreshTitle {
  NSString* selected = _projection.selected() < 0 ? nil : labelText(_projection.label(_projection.selected()));
  UIButtonConfiguration* configuration = _button.configuration;
  configuration.title = _suggestionMode ? nil : (selected ?: @"Select…");
  _button.configuration = configuration;
  _button.accessibilityValue = _suggestionMode ? nil : (selected ?: @"No selection");
}

- (CGFloat)rowHeight {
  return std::max<CGFloat>(44, std::ceil([UIFont preferredFontForTextStyle:UIFontTextStyleBody].lineHeight + 16));
}

- (std::optional<PickerRect>)placementIn:(UIView*)view {
  if (!view || !_button.window || !_host) return {};
  UIView* host = _host;
  const auto insets = host.safeAreaInsets;
  const auto bounds = host.bounds;
  const CGRect safe = CGRectMake(bounds.origin.x + insets.left, bounds.origin.y + insets.top,
    bounds.size.width - insets.left - insets.right, bounds.size.height - insets.top - insets.bottom);
  const auto area = rect([host convertRect:safe toView:view]);
  return pickerPlacement(area, rect([_button convertRect:_button.bounds toView:view]),
    static_cast<std::size_t>(_projection.rowCount()), [self rowHeight]);
}

- (void)position {
  if (!self.isOpen) return;
  auto target = [self placementIn:_overlay];
  if (!target) { [self closeRestoringFocus:YES]; return; }
  const CGRect frame = CGRectMake(target->x, target->y, target->width, target->height);
  const CGFloat rowHeight = [self rowHeight];
  if (_table.rowHeight != rowHeight) _table.rowHeight = rowHeight;
  if (!CGRectEqualToRect(_table.frame, frame)) _table.frame = frame;
}

- (void)refreshVisiblePaint {
  for(UITableViewCell* cell in _table.visibleCells) {
    NSIndexPath* path=[_table indexPathForCell:cell];
    if(path&&path.row>=0&&path.row<_projection.rowCount())
      [self configureCell:cell index:static_cast<int>(path.row)];
  }
}

- (void)applyTablePaint {
  if(!_table)return;
  _table.backgroundColor=_forcedChoice?uiColor(_forcedChoice->surface):_nativeTableBackground;
  _table.separatorColor=_forcedChoice?uiColor(_forcedChoice->border):_nativeSeparatorColor;
  [self refreshVisiblePaint];
}

- (void)setForcedChoicePaint:(const std::optional<ForcedChoicePaint>&)paint {
  if(_forcedChoice==paint)return;
  _forcedChoice=paint;[self applyTablePaint];
}

- (void)revealHighlight {
  if (!self.isOpen || _highlight < 0 || _highlight >= _projection.count()) { [self refreshVisiblePaint];return; }
  NSIndexPath* path = [NSIndexPath indexPathForRow:_projection.rowFor(_highlight) inSection:0];
  [_table selectRowAtIndexPath:path animated:NO scrollPosition:UITableViewScrollPositionNone];
  [_table scrollToRowAtIndexPath:path atScrollPosition:UITableViewScrollPositionNone animated:NO];
  if(_forcedChoice)[self refreshVisiblePaint];
}

- (void)openPicker {
  __attribute__((objc_precise_lifetime)) LBUIKitDropdown* keepAlive = self;
  UIView* host = _host;
  if (!_enabled || !_action || !host || self.isOpen || !_projection.rowCount()) return;
  [host layoutIfNeeded];
  if (!_action || !_enabled || ![self placementIn:host]) return; // No complete row fits.
  LBUIKitDropdown* previous = activePicker;
  [previous close];
  activePicker = self;
  _highlight = _projection.initialHighlight();_pressedRow=-1;
  _overlay = [[LBPickerOverlay alloc] initWithFrame:host.bounds];
  _overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  _overlay.backgroundColor = UIColor.clearColor;
  _overlay.accessibilityViewIsModal = YES;
  UIControl* backdrop = [[UIControl alloc] initWithFrame:_overlay.bounds];
  backdrop.isAccessibilityElement = NO;
  __weak LBUIKitDropdown* weakSelf = self;
  __weak LBPickerOverlay* weakOverlay = _overlay;
  [backdrop addAction:[UIAction actionWithHandler:^(UIAction*) {
    LBUIKitDropdown* picker = weakSelf;
    LBPickerOverlay* overlay = weakOverlay;
    [picker closeFrom:overlay];
  }] forControlEvents:UIControlEventTouchUpInside];
  _overlay.backdrop = backdrop;
  [_overlay addSubview:backdrop];
  _overlay.onLayout = ^{
    LBUIKitDropdown* picker = weakSelf;
    LBPickerOverlay* overlay = weakOverlay;
    if ([picker ownsOverlay:overlay]) [picker position];
  };
  _overlay.onCommand = ^(int key) {
    LBUIKitDropdown* picker = weakSelf;
    LBPickerOverlay* overlay = weakOverlay;
    if ([picker ownsOverlay:overlay]) [picker navigate:key];
  };

  _table = [[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
  _table.dataSource = self;
  _table.delegate = self;
  _table.rowHeight = [self rowHeight];
  _table.estimatedRowHeight = 0; // Fixed height: no per-row measuring delegate.
  _table.sectionHeaderTopPadding = 0;
  _table.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  _table.backgroundColor = UIColor.secondarySystemBackgroundColor;
  _nativeTableBackground=_table.backgroundColor;_nativeSeparatorColor=_table.separatorColor;
  [self applyTablePaint];
  _table.clipsToBounds = YES;
  [_table registerClass:LBPickerCell.class forCellReuseIdentifier:@"LadybyteOption"];
  [_overlay addSubview:_table];
  [host addSubview:_overlay];
  [self position];
  if (!self.isOpen) return;
  [_table reloadData];
  [_table layoutIfNeeded];
  [self revealHighlight];
  [_overlay becomeFirstResponder];
  if (self.isOpen) {
    UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, _table);
    if(_openAction)_openAction(YES);
  }
}

- (void)toggle {
  if (self.isOpen) [self closeRestoringFocus:YES];
  else [self openPicker];
}

- (void)closeRestoringFocus:(BOOL)restore {
  if (!_overlay) return;
  // Stop all native callbacks before releasing views; no asynchronous
  // presentation/controller owns this popup.
  LBPickerOverlay* overlay = _overlay;
  _overlay = nil;
  if (activePicker == self) activePicker = nil;
  overlay.onLayout = nil;
  overlay.onCommand = nil;
  _table.delegate = nil;
  _table.dataSource = nil;
  _table = nil;
  _highlight = -1;_pressedRow=-1;
  _nativeTableBackground=nil;_nativeSeparatorColor=nil;
  [overlay resignFirstResponder];
  [overlay removeFromSuperview];
  if(_openAction)_openAction(NO);
  if (restore && _enabled && _button.window)
    UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, _button);
}
- (void)close { [self closeRestoringFocus:NO]; }
- (BOOL)ownsOverlay:(LBPickerOverlay*)overlay { return overlay && overlay == _overlay; }
- (void)closeFrom:(LBPickerOverlay*)overlay {
  if ([self ownsOverlay:overlay]) [self closeRestoringFocus:YES];
}

- (void)choose:(int)index {
  __attribute__((objc_precise_lifetime)) LBUIKitDropdown* keepAlive = self;
  if (!self.isOpen || !_enabled || !_action || !_projection.selectable(index)) return;
  // Dismiss before dispatch, so isOpen() is false in the change callback.
  [self closeRestoringFocus:NO];
  auto action = _action;
  if (action) action(index);
  if (_action && _enabled && _button.window)
    UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, _button);
}

- (void)navigate:(int)key {
  if (!self.isOpen || !_enabled) return;
  if (key == 3) { [self closeRestoringFocus:YES]; return; }
  if (key == 0) { [self choose:_highlight]; return; }
  if (key == -2) _highlight = _projection.first();
  else if (key == 2) _highlight = _projection.last();
  else _highlight = _projection.advance(_highlight, key);
  [self revealHighlight];
}

- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section {
  return table == _table && section == 0 ? _projection.rowCount() : 0;
}
- (void)configureCell:(UITableViewCell*)cell index:(int)index {
  // Reconfigure only a recycled/visible cell, not a row for every option.
  UIListContentConfiguration* content = [UIListContentConfiguration cellConfiguration];
  const auto& row = _projection.row(index);
  content.text = labelText(row.label);
  const auto paint=_forcedChoice?std::optional(_forcedChoice->row(row,
    _pressedRow>=0?_pressedRow==index:row.index==_highlight)):std::nullopt;
  [(LBPickerCell*)cell applyForcedPaint:paint];
  content.textProperties.color = paint?uiColor(paint->foreground):row.disabled ? UIColor.secondaryLabelColor : UIColor.labelColor;
  if (row.index < 0) content.textProperties.font = [UIFont boldSystemFontOfSize:UIFont.systemFontSize];
  cell.indentationLevel = row.grouped ? 1 : 0;
  cell.selectionStyle = (paint||row.disabled) ? UITableViewCellSelectionStyleNone : UITableViewCellSelectionStyleDefault;
  content.textProperties.numberOfLines = 1;
  content.textProperties.lineBreakMode = NSLineBreakByTruncatingTail;
  cell.contentConfiguration = content;
  cell.accessibilityLabel = content.text;
  cell.accessibilityTraits = row.index < 0 ? UIAccessibilityTraitHeader : (row.disabled ? UIAccessibilityTraitNotEnabled : UIAccessibilityTraitButton);
  cell.accessoryType = row.index >= 0 && row.index == _projection.selected()
    ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
}
- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  UITableViewCell* cell = [table dequeueReusableCellWithIdentifier:@"LadybyteOption" forIndexPath:path];
  if (table == _table && path.row >= 0 && path.row < _projection.rowCount())
    [self configureCell:cell index:static_cast<int>(path.row)];
  else {
    [(LBPickerCell*)cell applyForcedPaint:std::nullopt];
    cell.contentConfiguration = nil;
    cell.accessibilityLabel = nil;
    cell.accessoryType = UITableViewCellAccessoryNone;
  }
  return cell;
}
- (void)tableView:(UITableView*)table didHighlightRowAtIndexPath:(NSIndexPath*)path {
  if(table!=_table||path.row<0||path.row>=_projection.rowCount()||_projection.row(static_cast<int>(path.row)).disabled)return;
  _pressedRow=path.row;
  if(_forcedChoice)[self refreshVisiblePaint];
}
- (void)tableView:(UITableView*)table didUnhighlightRowAtIndexPath:(NSIndexPath*)path {
  if(table!=_table||_pressedRow!=path.row)return;
  _pressedRow=-1;
  if(_forcedChoice)[self refreshVisiblePaint];
}
- (NSIndexPath*)tableView:(UITableView*)table willSelectRowAtIndexPath:(NSIndexPath*)path {
  if (table != _table || path.row < 0 || path.row >= _projection.rowCount() ||
      _projection.row(static_cast<int>(path.row)).disabled) return nil;
  return path;
}
- (void)tableView:(UITableView*)table didSelectRowAtIndexPath:(NSIndexPath*)path {
  if (table == _table && path.row >= 0 && path.row < _projection.rowCount())
    [self choose:_projection.row(static_cast<int>(path.row)).index];
}

- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number {
  if (op == "optionsBegin") _projection.begin();
  else if (op == "option") _projection.append(data, number != 0);
  else if (op == "optionsGroup") _projection.group(data, number != 0);
  else if (op == "optionsGroupEnd") _projection.endGroup();
  else if (op == "optionValue") { /* Value is retained by C++, not the presentation. */ }
  else if (op == "optionsCommit" || op == "selectedIndex") {
    if (!std::isfinite(number) || std::trunc(number) != number || number < -1
        || number > std::numeric_limits<int>::max())
      throw std::out_of_range("Invalid UIKit selection");
    const int index = static_cast<int>(number);
    if (op == "optionsCommit") {
      // As on SDL, replacing items dismisses the old picker before swapping.
      [self closeRestoringFocus:YES];
      _projection.commit(index);
      [self refreshTitle];
    } else {
      if (_projection.selected() == index) return;
      _projection.select(index);
      [self refreshTitle];
      if (self.isOpen) {
        // Only refresh cells in the viewport; no all-item scan or reload.
        for (UITableViewCell* cell in _table.visibleCells) {
          NSIndexPath* path = [_table indexPathForCell:cell];
          if (path && path.row >= 0 && path.row < _projection.rowCount())
            [self configureCell:cell index:static_cast<int>(path.row)];
        }
        _highlight = _projection.initialHighlight();
        [self revealHighlight];
      }
    }
  } else throw std::logic_error("Unsupported UIKit dropdown operation");
}
- (void)setOpenAction:(void (^)(BOOL))action {
  _openAction = [action copy];
}
- (void)setSuggestionMode {
  _suggestionMode = YES;
  _button.accessibilityLabel = @"Suggestions";
  [self refreshTitle];
}
- (void)setEnabled:(BOOL)enabled {
  _enabled = enabled;
  _button.enabled = enabled;
  if (!enabled) [self close];
}
- (void)disconnect {
  _action = nil;
  _openAction = nil;
  [self close];
  _host = nil;
}
@end

namespace ladybyte::ui::ios_detail {
  void layoutPopups() { LBUIKitDropdown* picker = activePicker; [picker position]; }
  void dismissPopups(UIView* host) {
    LBUIKitDropdown* picker = activePicker;
    if ([picker host] == host) [picker close];
  }
}
