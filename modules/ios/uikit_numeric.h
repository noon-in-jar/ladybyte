#pragma once
#import <UIKit/UIKit.h>
#include <ladybyte/ui/contract.h>
#include <string_view>
#include "style_tree.h"

// Projection only: the common C++ range model owns values and dispatch.
@interface LBUIKitNumber : NSObject <UITextFieldDelegate>
- (instancetype)initWithType:(ladybyte::ui::Type)type action:(void (^)(int, double))action;
@property(nonatomic, readonly) UIView* view;
@property(nonatomic, readonly) UIView* controlView;
- (void)apply:(std::string_view)operation number:(double)number;
- (void)setRangeStateAction:(void (^)(ladybyte::ui::RangeConstraintState))action;
- (void)setEnabled:(BOOL)enabled;
- (void)setPresented:(BOOL)presented;
- (void)setForcedProgressTint:(UIColor*)fill track:(UIColor*)track;
- (void)setForcedPickerPaint:(const std::optional<ladybyte::ui::ios_detail::ForcedPickerPaint>&)paint;
- (void)disconnect;
@end
