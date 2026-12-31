#pragma once
#import <UIKit/UIKit.h>
#include "choice_paint.h"
#include <optional>
#include <string>
#include <string_view>

// UIKit owns text input, selection, and IME. The portable C++ model owns
// committed values, validation, bindings and typed events.
@interface LBUIKitEditor : NSObject <UITextFieldDelegate, UITextViewDelegate>
- (instancetype)initWithMultiline:(BOOL)multiline action:(void (^)(int))action;
@property(nonatomic, readonly) UIView* view;
@property(nonatomic, readonly) UIView* controlView;
@property(nonatomic, readonly) UILabel* placeholderView;
- (void)setSuggestionHost:(UIView*)host action:(void (^)(int))action;
// Observe only displayed emptiness, including marked text; no value exposure.
- (BOOL)displayedValueEmpty;
- (void)setDisplayedEmptyAction:(void (^)(BOOL))action;
- (std::string)readText;
- (void)apply:(std::string_view)operation data:(const std::string&)data number:(double)number;
- (void)setEnabled:(BOOL)enabled;
- (void)setForcedSuggestionPaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint;
- (void)setForcedCaretTint:(UIColor*)tint;
// -1: natural, 0: explicit LTR, 1: explicit RTL.
- (void)setTextDirection:(NSInteger)direction;
- (void)disconnect;
@end
