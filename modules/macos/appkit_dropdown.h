#pragma once
#import <AppKit/AppKit.h>
#include "../ios/choice_paint.h"
#include <optional>
#include <string>

@interface LBMacDropdown : NSObject <NSTableViewDataSource, NSTableViewDelegate, NSPopoverDelegate>
- (instancetype)initWithAction:(void (^)(int))action;
@property (nonatomic, readonly) NSButton* view;
@property (nonatomic, readonly, getter=isOpen) BOOL open;
- (void)toggle;
- (void)styleFont:(NSFont*)font color:(NSColor*)color;
- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number;
- (void)setSuggestionMode;
- (void)setOpenAction:(void (^)(BOOL))action;
- (void)setEnabled:(BOOL)enabled;
- (void)setForcedChoicePaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint;
- (void)close;
- (void)disconnect;
@end
