#import "appkit_dropdown.h"

#include <algorithm>
#include <stdexcept>

#include "../ios/picker_projection.h"

namespace {
  NSString* labelText(std::string_view value) {
    auto* text = [[NSString alloc] initWithBytes:value.data()
                                          length:value.size()
                                        encoding:NSUTF8StringEncoding];
    if (!text) {
      throw std::invalid_argument("Invalid AppKit selection label");
    }
    return text;
  }
}  // namespace

@interface LBMacTable : NSTableView
@property (nonatomic, copy) void (^choose)(void);
@property (nonatomic, copy) void (^cancel)(void);
@end
@implementation LBMacTable

- (void)keyDown:(NSEvent*)event {
  __attribute__((objc_precise_lifetime)) LBMacTable* keepAlive = self;
  NSString* key = event.charactersIgnoringModifiers;
  if ([key isEqualToString:@"\r"] || [key isEqualToString:@"\n"] || [key isEqualToString:@" "]) {
    if (self.choose) {
      self.choose();
    }
  } else if ([key isEqualToString:@"\x1b"]) {
    if (self.cancel) {
      self.cancel();
    }
  } else {
    [super keyDown:event];
  }
}

@end

static __weak LBMacDropdown* activeDropdown;

@implementation LBMacDropdown {
  NSButton* _button;
  NSPopover* _popover;
  LBMacTable* _table;
  ladybyte::ui::ios_detail::PickerProjection _projection;
  void (^_action)(int);
  void (^_openAction)(BOOL);
  BOOL _enabled, _suggestionMode;
  NSFont* _font;
  NSColor* _color;
}

- (instancetype)initWithAction:(void (^)(int))action {
  if (!(self = [super init])) {
    return nil;
  }
  _enabled = YES;
  _action = [action copy];
  _button = [NSButton buttonWithTitle:@"Select…" target:nil action:nullptr];
  _button.bezelStyle = NSBezelStyleRounded;
  _button.image = [NSImage imageWithSystemSymbolName:@"chevron.down" accessibilityDescription:nil];
  _button.imagePosition = NSImageTrailing;
  _button.lineBreakMode = NSLineBreakByTruncatingTail;
  [self refreshTitle];
  return self;
}

- (NSButton*)view {
  return _button;
}

- (BOOL)isOpen {
  return _popover.shown;
}

- (void)refreshTitle {
  NSString* value =
    _projection.selected() < 0 ? nil : labelText(_projection.label(_projection.selected()));
  NSString* title = _suggestionMode ? @"" : (value ?: @"Select…");
  _button.font = _font ?: [NSFont systemFontOfSize:NSFont.systemFontSize];
  if (_color) {
    _button.attributedTitle = [[NSAttributedString alloc]
      initWithString:title
          attributes:@{NSForegroundColorAttributeName: _color, NSFontAttributeName: _button.font}];
  } else {
    _button.title = title;
  }
  [_button setAccessibilityValue:_suggestionMode ? nil : (value ?: @"No selection")];
  _button.enabled = _enabled && _projection.rowCount() > 0;
}

- (void)styleFont:(NSFont*)font color:(NSColor*)color {
  _font = font;
  _color = color;
  [self refreshTitle];
}

- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number {
  if (op == "optionsBegin") {
    _projection.begin();
  } else if (op == "option") {
    _projection.append(data, number != 0);
  } else if (op == "optionsGroup") {
    _projection.group(data, number != 0);
  } else if (op == "optionsGroupEnd") {
    _projection.endGroup();
  } else if (op == "optionValue") {
    // Value is retained by C++, not the presentation.
  } else if (op == "optionsCommit") {
    [self close];
    _projection.commit(static_cast<int>(number));
    [self refreshTitle];
  } else if (op == "selectedIndex") {
    _projection.select(static_cast<int>(number));
    [self refreshTitle];
    if (self.open && _projection.selectable(_projection.selected())) {
      [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:_projection.rowFor(_projection.selected())]
          byExtendingSelection:NO];
      [_table scrollRowToVisible:_projection.rowFor(_projection.selected())];
    } else if (self.open) {
      [_table deselectAll:nil];
    }
  } else {
    throw std::logic_error("Unsupported AppKit dropdown operation");
  }
}

- (void)setOpenAction:(void (^)(BOOL))action {
  _openAction = [action copy];
}
- (void)setSuggestionMode {
  _suggestionMode = YES;
  _button.target = self;
  _button.action = @selector(toggleFromButton:);
  [_button setAccessibilityLabel:@"Suggestions"];
  [self refreshTitle];
}
- (void)toggleFromButton:(id)sender { [self toggle]; }

- (void)setEnabled:(BOOL)enabled {
  if (_enabled == enabled) {
    return;
  }
  _enabled = enabled;
  if (!enabled) {
    [self close];
  }
  [self refreshTitle];
}

- (void)toggle {
  if (self.open) {
    [self close];
    return;
  }
  if (!_enabled || !_button.window || !_projection.rowCount() || !_action) {
    return;
  }
  [activeDropdown close];
  activeDropdown = self;
  constexpr CGFloat rowHeight = 26;
  const CGFloat width = std::max<CGFloat>(160, _button.bounds.size.width);
  const CGFloat height = std::min(_projection.rowCount(), 8) * rowHeight;
  NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
  scroll.hasVerticalScroller = YES;
  scroll.autohidesScrollers = YES;
  scroll.automaticallyAdjustsContentInsets = NO;
  _table = [[LBMacTable alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
  _table.rowHeight = rowHeight;
  _table.intercellSpacing = NSMakeSize(0, 0);
  _table.usesAutomaticRowHeights = NO;
  _table.headerView = nil;
  _table.allowsMultipleSelection = NO;
  _table.allowsEmptySelection = YES;
  _table.columnAutoresizingStyle = NSTableViewUniformColumnAutoresizingStyle;
  NSTableColumn* column = [[NSTableColumn alloc] initWithIdentifier:@"option"];
  column.width = width;
  [_table addTableColumn:column];
  _table.dataSource = self;
  _table.delegate = self;
  _table.target = self;
  _table.action = @selector(clicked:);
  __weak LBMacDropdown* weakSelf = self;
  _table.choose = ^{
    LBMacDropdown* picker = weakSelf;
    if (picker) {
      [picker commitRow:picker->_table.selectedRow];
    }
  };
  _table.cancel = ^{
    LBMacDropdown* picker = weakSelf;
    [picker closeRestoringFocus:YES];
  };
  scroll.documentView = _table;
  NSViewController* controller = [[NSViewController alloc] init];
  controller.view = scroll;
  _popover = [[NSPopover alloc] init];
  _popover.behavior = NSPopoverBehaviorTransient;
  _popover.delegate = self;
  _popover.contentViewController = controller;
  _popover.contentSize = NSMakeSize(width, height);
  [_popover showRelativeToRect:_button.bounds ofView:_button preferredEdge:NSRectEdgeMinY];
  [_table reloadData];
  int index = _projection.initialHighlight();
  if (index >= 0) {
    [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:_projection.rowFor(index)] byExtendingSelection:NO];
    [_table scrollRowToVisible:_projection.rowFor(index)];
  }
  [_table.window makeFirstResponder:_table];
  if(self.open&&_openAction)_openAction(YES);
}

- (NSInteger)numberOfRowsInTableView:(NSTableView*)table {
  return _projection.rowCount();
}

- (NSView*)tableView:(NSTableView*)table
  viewForTableColumn:(NSTableColumn*)column
                 row:(NSInteger)row {
  NSTextField* cell = (NSTextField*)[table makeViewWithIdentifier:@"option" owner:self];
  if (!cell) {
    cell = [NSTextField labelWithString:@""];
    cell.identifier = @"option";
    cell.lineBreakMode = NSLineBreakByTruncatingTail;
  }
  const auto& entry = _projection.row(static_cast<int>(row));
  cell.stringValue = labelText(entry.grouped ? "    " + entry.label : entry.label);
  cell.textColor = entry.disabled ? NSColor.secondaryLabelColor : NSColor.labelColor;
  cell.font = entry.index < 0 ? [NSFont boldSystemFontOfSize:NSFont.systemFontSize] : [NSFont systemFontOfSize:NSFont.systemFontSize];
  return cell;
}

- (BOOL)tableView:(NSTableView*)table shouldSelectRow:(NSInteger)row {
  return row >= 0 && row < _projection.rowCount() && !_projection.row(static_cast<int>(row)).disabled;
}

- (void)clicked:(id)sender {
  [self commitRow:_table.clickedRow];
}

- (void)commitRow:(NSInteger)row {
  if (row < 0 || row >= _projection.rowCount() || _projection.row(static_cast<int>(row)).disabled || !_enabled || !self.open) {
    return;
  }
  __attribute__((objc_precise_lifetime)) LBMacDropdown* keepAlive = self;
  auto action = _action;
  int index = _projection.row(static_cast<int>(row)).index;
  [self closeRestoringFocus:YES];
  if (action) {
    action(index);
  }
}

- (void)closeRestoringFocus:(BOOL)restore {
  NSPopover* popover = _popover;
  _popover = nil;
  _table.target = nil;
  _table.action = nullptr;
  _table.dataSource = nil;
  _table.delegate = nil;
  _table.choose = nil;
  _table.cancel = nil;
  _table = nil;
  popover.delegate = nil;
  [popover close];
  if(_openAction)_openAction(NO);
  if (activeDropdown == self) {
    activeDropdown = nil;
  }
  if (restore && _enabled) {
    [_button.window makeFirstResponder:_button];
  }
}

- (void)close {
  [self closeRestoringFocus:NO];
}

- (void)popoverDidShow:(NSNotification*)note {
  if(note.object==_popover&&self.open&&_openAction)_openAction(YES);
}
- (void)popoverDidClose:(NSNotification*)note {
  if (note.object == _popover) {
    [self close];
  }
}

- (void)disconnect {
  _action = nil;
  _openAction = nil;
  [self close];
}

@end
