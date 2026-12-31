#import "uikit_style.h"
#import <QuartzCore/QuartzCore.h>
#include "../ui/portable/apple_css_radius.h"

@interface LBCssSurface : UIView
- (void)applyBackground:(UIColor*)background border:(const ladybyte::ui::ios_detail::UniformBorder&)border;
- (void)refreshCssFrame;
@end
@implementation LBCssSurface {
  UIColor* _cssBackground;
  ladybyte::ui::ios_detail::UniformBorder _cssBorder;
}
- (void)applyBackground:(UIColor*)background border:(const ladybyte::ui::ios_detail::UniformBorder&)border {
  _cssBackground=background;_cssBorder=border;
  [self refreshCssFrame];
}
- (void)refreshCssFrame {
  using namespace ladybyte::ui;
  if(_cssBorder.cornerShape) {
    portable_detail::paintCssCornerLayer(self.layer,*_cssBorder.cornerShape,
      _cssBackground.CGColor,(_cssBorder.color?ios_detail::uiColor(*_cssBorder.color):UIColor.labelColor).CGColor,
      _cssBorder.width);
  } else {
    portable_detail::clearCssCornerLayer(self.layer);
    self.backgroundColor=_cssBackground;
    self.layer.borderWidth=_cssBorder.width;
    self.layer.borderColor=(_cssBorder.color?ios_detail::uiColor(*_cssBorder.color):UIColor.labelColor).CGColor;
    self.layer.cornerRadius=_cssBorder.radius;
  }
}
- (void)layoutSubviews { [super layoutSubviews]; [self refreshCssFrame]; }
@end

@interface LBCssGeneratedStack : UIStackView
- (void)applyGenerated:(const ladybyte::ui::detail::GeneratedText&)spec;
- (void)refreshGeneratedFrame;
@end
@implementation LBCssGeneratedStack {
  std::optional<ladybyte::ui::detail::Frame> _cornerShape;
  UIColor* _cssBackground;
  float _radius;
}
- (void)applyGenerated:(const ladybyte::ui::detail::GeneratedText&)spec {
  _cornerShape=spec.cornerShape;_radius=spec.radius;
  _cssBackground=spec.background?ladybyte::ui::ios_detail::uiColor(*spec.background):UIColor.clearColor;
  [self refreshGeneratedFrame];
}
- (void)refreshGeneratedFrame {
  using namespace ladybyte::ui;
  if(_cornerShape)portable_detail::paintCssCornerLayer(self.layer,*_cornerShape,_cssBackground.CGColor,nullptr,0);
  else {
    portable_detail::clearCssCornerLayer(self.layer);
    self.backgroundColor=_cssBackground;
    self.layer.cornerRadius=_radius;
  }
}
- (void)layoutSubviews { [super layoutSubviews]; if(_cornerShape)[self refreshGeneratedFrame]; }
@end

namespace ladybyte::ui::ios_detail {
  UIColor* uiColor(Color c) {
    return [UIColor colorWithRed:c.red/255.0 green:c.green/255.0 blue:c.blue/255.0 alpha:c.alpha/255.0];
  }

  UIFont* fontFor(UIFont* original, const BasicCssStyle& style, StyleTree& tree) {
    if (!original) original = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    if (!style.fontSize && !style.family && !style.bold && !style.italic) return original;
    CGFloat size = style.fontSize.value_or(original.pointSize);
    UIFont* result = [original fontWithSize:size];
    if (style.family) {
      auto name = *style.family;
      if (name.size() >= 2 && (name.front() == '"' || name.front() == '\'') && name.front() == name.back())
        name = name.substr(1, name.size() - 2);
      if (name == "system" || name == "system-ui" || name == "sans-serif") result = [UIFont systemFontOfSize:size];
      else if(name=="monospace")result=[UIFont monospacedSystemFontOfSize:size weight:UIFontWeightRegular];
      else {
        NSString* family = [[NSString alloc] initWithBytes:name.data() length:name.size() encoding:NSUTF8StringEncoding];
        UIFont* requested = family ? [UIFont fontWithName:family size:size] : nil;
        if (requested) result = requested;
        else tree.warn("UIKit CSS font not available: " + name);
      }
    }
    UIFontDescriptorSymbolicTraits traits = result.fontDescriptor.symbolicTraits;
    if (style.bold) {
      if (*style.bold) traits |= UIFontDescriptorTraitBold;
      else traits &= ~UIFontDescriptorTraitBold;
    }
    if (style.italic) {
      if (*style.italic) traits |= UIFontDescriptorTraitItalic;
      else traits &= ~UIFontDescriptorTraitItalic;
    }
    UIFontDescriptor* descriptor = [result.fontDescriptor fontDescriptorWithSymbolicTraits:traits];
    return descriptor ? [UIFont fontWithDescriptor:descriptor size:size] : result;
  }

  StyleTarget::StyleTarget(UIView* target, bool isRoot, bool isPlaceholder)
    : view(target), background(target.backgroundColor),
      placeholder(isPlaceholder), root(isRoot) {
    if ([view isKindOfClass:UILabel.class]) {
      UILabel* label = (UILabel*)view;
      font = label.font; textColor = label.textColor; dynamicType = label.adjustsFontForContentSizeCategory;
    } else if ([view isKindOfClass:UITextField.class]) {
      UITextField* field = (UITextField*)view;
      font = field.font; textColor = field.textColor; dynamicType = field.adjustsFontForContentSizeCategory;
      fieldBorder = field.borderStyle;
    } else if ([view isKindOfClass:UITextView.class]) {
      UITextView* area = (UITextView*)view;
      font = area.font; textColor = area.textColor; dynamicType = area.adjustsFontForContentSizeCategory;
    } else if ([view isKindOfClass:UIButton.class]) {
      UIButton* control = (UIButton*)view;
      button = [control.configuration copy];
      textColor = [control titleColorForState:UIControlStateNormal];
      font = control.titleLabel.font;
    } else if ([view isKindOfClass:UISlider.class]) {
      auto* slider = (UISlider*)view;
      track = slider.minimumTrackTintColor;
      inactiveTrack = slider.maximumTrackTintColor;
      thumb = slider.thumbTintColor;
    } else if ([view isKindOfClass:UIProgressView.class]) {
      auto* progress = (UIProgressView*)view;
      track = progress.progressTintColor;
      inactiveTrack = progress.trackTintColor;
    } else if ([view isKindOfClass:UISwitch.class]) {
      auto* control = (UISwitch*)view;
      track = control.onTintColor;
      thumb = control.thumbTintColor;
    }
  }

  void StyleTarget::apply(const BasicCssStyle& style, bool customFrame, bool suppressBackground, StyleTree& tree, const ForcedControlPaint* forced) {
    const auto selectedColor = placeholder ? style.placeholder : style.foreground;
    UIColor* foreground = selectedColor ? uiColor(*selectedColor) : nil;
    if(placeholder&&style.placeholderFromText)
      foreground=style.foreground?uiColor(*style.foreground):UIColor.labelColor;
    const bool customFont = style.fontSize || style.family || style.bold || style.italic;
    UIFont* nextFont = customFont && (font || button) ? fontFor(font, style, tree) : font;
    // The UIKit tint is a control accent, not the inherited CSS text color.
    // In particular a filled UIButton derives its background from tint.
    if (root) view.backgroundColor = suppressBackground ? UIColor.clearColor : background;
    if ([view isKindOfClass:UILabel.class]) {
      UILabel* label = (UILabel*)view;
      label.font = nextFont;
      label.textColor = foreground ?: textColor;
      label.adjustsFontForContentSizeCategory = !customFont && dynamicType;
    } else if ([view isKindOfClass:UITextField.class]) {
      UITextField* field = (UITextField*)view;
      field.font = nextFont;
      field.textColor = foreground ?: textColor;
      field.adjustsFontForContentSizeCategory = !customFont && dynamicType;
      field.borderStyle = root && customFrame ? UITextBorderStyleNone : fieldBorder;
      NSString* value = field.placeholder;
      UIColor* hint=style.placeholderFromText?(field.textColor?:UIColor.labelColor)
        :style.placeholder?uiColor(*style.placeholder):nil;
      if (hint && value.length) {
        field.attributedPlaceholder = [[NSAttributedString alloc] initWithString:value
          attributes:@{NSForegroundColorAttributeName: hint}];
        placeholderStyled = true;
      } else if (placeholderStyled) {
        field.placeholder = value;
        placeholderStyled = false;
      }
    } else if ([view isKindOfClass:UITextView.class]) {
      UITextView* area = (UITextView*)view;
      area.font = nextFont;
      area.textColor = foreground ?: textColor;
      area.adjustsFontForContentSizeCategory = !customFont && dynamicType;
    } else if ([view isKindOfClass:UIButton.class]) {
      UIButton* control = (UIButton*)view;
      if (button) {
        // Preserve the latest label and image, which the widget owns.
        UIButtonConfiguration* current = control.configuration;
        current.baseForegroundColor = foreground ?: button.baseForegroundColor;
        auto insets = button.contentInsets;
        if (root && style.padding) {
          const bool rtl=style.direction==Direction::RightToLeft;
          if (style.paddingSet[rtl?2:0]) insets.leading=0;
          if (style.paddingSet[1]) insets.top=0;
          if (style.paddingSet[rtl?0:2]) insets.trailing=0;
          if (style.paddingSet[3]) insets.bottom=0;
        }
        current.contentInsets=insets;
        const bool authoredSurface = root && (customFrame || suppressBackground);
        // Clear both configuration layers when painting our own CSS surface.
        // A nil background color means UIKit may resolve the control tint.
        current.baseBackgroundColor = authoredSurface ? UIColor.clearColor : button.baseBackgroundColor;
        current.background = authoredSurface ? [UIBackgroundConfiguration clearConfiguration] : button.background;
        if (customFont && nextFont) {
          current.titleTextAttributesTransformer = ^NSDictionary<NSString*, id>*(NSDictionary<NSString*, id>* attributes) {
            NSMutableDictionary<NSString*, id>* modified = [attributes mutableCopy];
            modified[NSFontAttributeName] = nextFont;
            return modified;
          };
        } else current.titleTextAttributesTransformer = button.titleTextAttributesTransformer;
        control.configuration = current;
      } else {
        control.titleLabel.font = nextFont;
        [control setTitleColor:foreground ?: textColor forState:UIControlStateNormal];
      }
    } else if ([view isKindOfClass:UISlider.class]) {
      auto* slider = (UISlider*)view;
      slider.minimumTrackTintColor = forced ? uiColor(forced->active) : foreground ?: track;
      slider.maximumTrackTintColor = forced ? uiColor(forced->track) : style.themeTrack ? uiColor(*style.themeTrack) : inactiveTrack;
      slider.thumbTintColor = forced ? uiColor(forced->thumb) : style.themeIndicator ? foreground : thumb;
    } else if ([view isKindOfClass:UIProgressView.class]) {
      auto* progress = (UIProgressView*)view;
      progress.progressTintColor = forced ? uiColor(forced->active) : foreground ?: track;
      progress.trackTintColor = forced ? uiColor(forced->track) : style.themeTrack ? uiColor(*style.themeTrack) : inactiveTrack;
    } else if ([view isKindOfClass:UISwitch.class]) {
      auto* control = (UISwitch*)view;
      // The theme indicator follows checked and disabled state; text keeps
      // its independent authored foreground.
      control.onTintColor = forced ? uiColor(forced->active) : style.themeIndicator ? uiColor(*style.themeIndicator) : foreground ?: track;
      control.thumbTintColor = forced ? uiColor(forced->thumb) : style.themeOnIndicator ? uiColor(*style.themeOnIndicator) : thumb;
      // The public tint controls the off-state outline where UIKit honors
      // it. Restore inherited tint when the private palette is removed.
      if(forced) {control.tintColor=uiColor(forced->indicator);forcedSwitchTint=true;}
      else if(forcedSwitchTint) {control.tintColor=nil;forcedSwitchTint=false;}
    }
  }

  UIView* makeCssSurface() { return [[LBCssSurface alloc] init]; }
  UIStackView* makeCssGeneratedStack(UILabel* label) {
    return [[LBCssGeneratedStack alloc] initWithArrangedSubviews:@[label]];
  }
  void paintGeneratedSurface(UIStackView* box,const detail::GeneratedText& spec) {
    [(LBCssGeneratedStack*)box applyGenerated:spec];
  }
  void paintSurface(UIView* surface, const std::optional<Color>& background, const UniformBorder& border) {
    [(LBCssSurface*)surface applyBackground:background?uiColor(*background):UIColor.clearColor border:border];
  }
}
