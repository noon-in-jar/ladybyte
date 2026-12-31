#pragma once
#import <AppKit/AppKit.h>
#include <string_view>
#include <ladybyte/ui/contract.h>

// The portable C++ SpinBox owns the range, value and event policy.
@interface LBMacSpinBox : NSObject <NSTextFieldDelegate>
- (instancetype)initWithAction:(void (^)(int, double))action;
@property (nonatomic, readonly) NSView* view;
@property (nonatomic, readonly) NSTextField* controlView;
@property (nonatomic, readonly) NSSize preferredSize;
@property (nonatomic, readonly) NSFont* defaultFont;
- (void)layout;
- (void)styleFont:(NSFont*)font color:(NSColor*)color;
- (void)setForcedFieldBackground:(NSColor*)background;
- (void)setAccessibleName:(NSString*)name;
- (void)apply:(std::string_view)op number:(double)number;
- (void)setRangeStateAction:(void (^)(ladybyte::ui::RangeConstraintState))action;
- (void)setEnabled:(BOOL)enabled;
- (void)disconnect;
@end
