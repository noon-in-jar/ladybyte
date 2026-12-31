#pragma once
#import <UIKit/UIKit.h>
#include "style_tree.h"

namespace ladybyte::ui::ios_detail {
  // Retain original UIKit defaults separately from authored values so
  // removing or changing CSS never leaves stale styling.
  struct StyleTarget {
      UIView* view;
      UIColor* background;
      UIColor* textColor = nil;
      UIColor* track = nil;
      UIColor* inactiveTrack = nil;
      UIColor* thumb = nil;
      UIFont* font = nil;
      UIButtonConfiguration* button = nil;
      UITextBorderStyle fieldBorder = UITextBorderStyleNone;
      BOOL dynamicType = NO;
      bool placeholder{}, root{}, placeholderStyled{}, forcedSwitchTint{};
      StyleTarget(UIView*, bool root = false, bool placeholder = false);
      void apply(const BasicCssStyle&, bool customFrame, bool suppressBackground, StyleTree&, const ForcedControlPaint* = nullptr);
  };
  UIFont* fontFor(UIFont*,const BasicCssStyle&,StyleTree&);
  UIColor* uiColor(Color);
  UIView* makeCssSurface();
  UIStackView* makeCssGeneratedStack(UILabel*);
  void paintGeneratedSurface(UIStackView*,const detail::GeneratedText&);
  void paintSurface(UIView*, const std::optional<Color>& background, const UniformBorder&);
}
