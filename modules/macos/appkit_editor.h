#pragma once
#import <AppKit/AppKit.h>
#include "../ios/choice_paint.h"
#include <optional>
#include <string>
#include <string_view>

@interface LBMacEditor : NSObject <NSTextFieldDelegate, NSTextViewDelegate>
- (instancetype)initWithMultiline:(BOOL)multiline action:(void (^)(int))action;
@property (nonatomic, readonly) NSView* view;
@property (nonatomic, readonly) NSView* controlView;
@property (nonatomic, readonly) NSSize preferredSize;
@property (nonatomic, readonly) NSFont* defaultFont;
@property (nonatomic, readonly) NSColor* defaultColor;
- (void)styleFont:(NSFont*)font color:(NSColor*)color placeholderColor:(NSColor*)placeholder;
- (void)setSuggestionAction:(void (^)(int))action;
// Observe only displayed emptiness, including marked text; no value exposure.
- (BOOL)displayedValueEmpty;
- (void)setDisplayedEmptyAction:(void (^)(BOOL))action;
- (std::string)readText;
- (void)apply:(std::string_view)op data:(const std::string&)data number:(double)number;
- (void)setEnabled:(BOOL)enabled;
- (void)setForcedSuggestionPaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint;
- (void)setForcedCaret:(NSColor*)caret selection:(NSColor*)selection ink:(NSColor*)ink;
// -1: natural, 0: explicit LTR, 1: explicit RTL.
- (void)setTextDirection:(NSInteger)direction;
- (void)disconnect;
@end
