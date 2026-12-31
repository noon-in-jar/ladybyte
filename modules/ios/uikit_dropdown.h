#pragma once
#import <UIKit/UIKit.h>
#include "choice_paint.h"
#include <optional>
#include <string>
#include <string_view>

@interface LBUIKitDropdown : NSObject <UITableViewDataSource, UITableViewDelegate>
- (instancetype)initWithHost:(UIView*)host action:(void (^)(int))action;
@property(nonatomic, readonly) UIButton* view;
@property(nonatomic, readonly, getter=isOpen) BOOL open;
- (void)apply:(std::string_view)operation data:(const std::string&)data number:(double)number;
- (void)setSuggestionMode;
- (void)setOpenAction:(void (^)(BOOL))action;
- (void)setEnabled:(BOOL)enabled;
- (void)setForcedChoicePaint:(const std::optional<ladybyte::ui::ios_detail::ForcedChoicePaint>&)paint;
- (void)close;
- (void)disconnect;
@end
