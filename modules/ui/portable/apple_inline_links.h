#pragma once
// Only included by Objective-C++ Apple adapters. Each anchor receives one
// native focusable button, with an exact text-run-shaped pointer hit region.
#import <CoreText/CoreText.h>
#import <QuartzCore/QuartzCore.h>
#include "apple_rich_text.h"
#include <map>
#include <vector>

namespace ladybyte::ui::portable_detail {
  struct AppleLinkGeometry {
    std::vector<CGRect> rects;
    std::string label;
  };

  inline std::map<NSInteger, AppleLinkGeometry> appleInlineLinks(NSAttributedString* text,
      CGRect textRect, bool flipped) {
    std::map<NSInteger, AppleLinkGeometry> result;
    if (!text.length || CGRectIsEmpty(textRect) || !hasInlineLink(text)) return result;
    const auto height = std::min(textRect.size.height, rubyTextSize(text,textRect.size.width).height);
    textRect.origin.y += (textRect.size.height-height)/2;
    textRect.size.height = height;
    CTFramesetterRef setter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)text);
    CGPathRef path = CGPathCreateWithRect(CGRectMake(0,0,textRect.size.width,textRect.size.height), nullptr);
    CTFrameRef frame = CTFramesetterCreateFrame(setter, CFRangeMake(0,0), path, nullptr);
    CFArrayRef lines = CTFrameGetLines(frame);
    CFIndex count = CFArrayGetCount(lines);
    std::vector<CGPoint> origins(count);
    if (count) CTFrameGetLineOrigins(frame, CFRangeMake(0,count), origins.data());
    for (CFIndex i = 0; i < count; ++i) {
      auto line = (CTLineRef)CFArrayGetValueAtIndex(lines, i);
      CFArrayRef runs = CTLineGetGlyphRuns(line);
      for (CFIndex j = 0; j < CFArrayGetCount(runs); ++j) {
        auto run = (CTRunRef)CFArrayGetValueAtIndex(runs,j);
        NSDictionary* attrs = (__bridge NSDictionary*)CTRunGetAttributes(run);
        NSNumber* index = attrs[LBInlineLinkIndex];
        if (!index || !CTRunGetGlyphCount(run)) continue;
        CGFloat ascent=0, descent=0;
        CTRunGetTypographicBounds(run, CFRangeMake(0,0), &ascent, &descent, nullptr);
        auto glyphs = CTRunGetGlyphCount(run);
        std::vector<CGPoint> positions(glyphs);
        std::vector<CGSize> advances(glyphs);
        CTRunGetPositions(run, CFRangeMake(0,glyphs), positions.data());
        CTRunGetAdvances(run, CFRangeMake(0,glyphs), advances.data());
        CGFloat left = positions.front().x, right = left;
        for (CFIndex glyph = 0; glyph < glyphs; ++glyph) {
          left = std::min({left, positions[glyph].x, positions[glyph].x + advances[glyph].width});
          right = std::max({right, positions[glyph].x, positions[glyph].x + advances[glyph].width});
        }
        if (right <= left) continue;
        auto y = origins[i].y + positions.front().y - descent;
        if (flipped) y = textRect.size.height - y - ascent - descent;
        auto rect = CGRectMake(textRect.origin.x + origins[i].x + left,
          textRect.origin.y + y,right-left,ascent+descent);
        rect = CGRectIntersection(rect,textRect);
        if (!CGRectIsEmpty(rect)) result[index.integerValue].rects.push_back(rect);
      }
    }
    // Reconstruct link labels in logical string order, not visual bidi order.
    for (NSUInteger offset = 0; offset < text.length;) {
      NSRange range{};
      NSNumber* value = [text attribute:LBInlineLinkIndex atIndex:offset effectiveRange:&range];
      if (value) {
        auto label = [text.string substringWithRange:range];
        const char* bytes = label.UTF8String;
        if (bytes) result[value.integerValue].label += bytes;
      }
      offset = NSMaxRange(range);
    }
    CFRelease(frame);
    CGPathRelease(path);
    CFRelease(setter);
    return result;
  }

  inline CGRect linkBounds(const std::vector<CGRect>& rects) {
    CGRect bounds = CGRectNull;
    for (auto rect : rects) bounds = CGRectUnion(bounds,rect);
    return bounds;
  }
}

#if defined(LB_UI_IOS)
@interface LBInlineLinkButton : UIButton
@property(nonatomic,copy) NSArray<NSValue*>* fragments;
@end
@implementation LBInlineLinkButton
- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent*)event {
  if (!self.enabled) return NO;
  for (NSValue* value in self.fragments) if (CGRectContainsPoint(value.CGRectValue,point)) return YES;
  return NO;
}
- (BOOL)canBecomeFocused { return self.enabled && !self.hidden && self.superview.userInteractionEnabled; }
- (void)didUpdateFocusInContext:(UIFocusUpdateContext*)context withAnimationCoordinator:(UIFocusAnimationCoordinator*)coordinator {
  [super didUpdateFocusInContext:context withAnimationCoordinator:coordinator];
  self.layer.borderColor = UIColor.systemBlueColor.CGColor;
  self.layer.borderWidth = context.nextFocusedView == self ? 2 : 0;
}
@end

@interface LBLinkLabel : LBRubyLabel
@property(nonatomic,copy) void (^linkAction)(NSInteger);
@property(nonatomic,copy) void (^associationAction)(void);
@property(nonatomic) BOOL linksEnabled;
@property(nonatomic) BOOL previousAccessibilityElement;
@property(nonatomic) BOOL linkAccessibility;
@property(nonatomic,strong) NSMutableDictionary<NSNumber*,LBInlineLinkButton*>* linkButtons;
@end
@implementation LBLinkLabel
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  if (self.associationAction && self.linksEnabled) self.associationAction();
  else [super touchesEnded:touches withEvent:event];
}
- (void)setAttributedText:(NSAttributedString*)text {
  [super setAttributedText:text];
  [self setNeedsLayout];
}
- (void)setText:(NSString*)text {
  [super setText:text];
  [self setNeedsLayout];
}
- (void)setLinksEnabled:(BOOL)enabled {
  _linksEnabled = enabled;
  for (LBInlineLinkButton* button in self.linkButtons.allValues) button.enabled = enabled;
}
- (void)activateInlineLink:(LBInlineLinkButton*)button {
  if (self.linkAction && button.enabled) self.linkAction(button.tag);
}
- (void)layoutSubviews {
  [super layoutSubviews];
  using namespace ladybyte::ui::portable_detail;
  auto rect = self.bounds;
  auto geometry = appleInlineLinks(self.attributedText,rect,true);
  if (!self.linkButtons) self.linkButtons = [NSMutableDictionary dictionary];
  for (NSNumber* key in [self.linkButtons.allKeys copy]) {
    if (!geometry.contains(key.integerValue) || geometry[key.integerValue].rects.empty()) {
      [self.linkButtons[key] removeFromSuperview]; [self.linkButtons removeObjectForKey:key];
    }
  }
  for (const auto& [index,item] : geometry) {
    if (item.rects.empty()) continue;
    NSNumber* key = @(index);
    auto* button = self.linkButtons[key];
    if (!button) {
      button = [[LBInlineLinkButton alloc] initWithFrame:CGRectZero];
      button.tag = index;
      button.backgroundColor = UIColor.clearColor;
      [button addTarget:self action:@selector(activateInlineLink:) forControlEvents:UIControlEventPrimaryActionTriggered];
      button.accessibilityTraits = UIAccessibilityTraitLink;
      [self addSubview:button]; self.linkButtons[key] = button;
    }
    const auto bounds = linkBounds(item.rects);
    button.enabled = self.linksEnabled;
    button.frame = bounds;
    NSMutableArray* fragments = [NSMutableArray array];
    for (auto fragment : item.rects) {
      fragment.origin.x -= bounds.origin.x; fragment.origin.y -= bounds.origin.y;
      [fragments addObject:[NSValue valueWithCGRect:fragment]];
    }
    button.fragments = fragments;
    button.accessibilityLabel = [NSString stringWithUTF8String:item.label.c_str()];
  }
  self.userInteractionEnabled = self.linkButtons.count != 0 || self.associationAction != nil;
  if (self.linkButtons.count && !self.linkAccessibility) {
    self.previousAccessibilityElement = self.isAccessibilityElement;
    self.linkAccessibility = YES;
    self.isAccessibilityElement = NO;
  } else if (!self.linkButtons.count && self.linkAccessibility) {
    self.linkAccessibility = NO;
    self.isAccessibilityElement = self.previousAccessibilityElement;
  }
}
@end
#else
@interface LBInlineLinkButton : NSButton
@property(nonatomic,copy) NSArray<NSValue*>* fragments;
@end
@implementation LBInlineLinkButton
- (NSView*)hitTest:(NSPoint)point {
  if (!self.enabled || self.hidden) return nil;
  auto local = [self convertPoint:point fromView:self.superview];
  for (NSValue* value in self.fragments) if (NSPointInRect(local,value.rectValue)) return self;
  return nil;
}
- (BOOL)acceptsFirstResponder { return self.enabled && !self.hidden; }
- (void)drawFocusRingMask {
  for (NSValue* value in self.fragments) NSRectFill(value.rectValue);
}
- (NSRect)focusRingMaskBounds { return self.bounds; }
@end

@interface LBLinkTextField : LBRubyTextField
@property(nonatomic,copy) void (^linkAction)(NSInteger);
@property(nonatomic,copy) void (^associationAction)(void);
@property(nonatomic) BOOL linksEnabled;
@property(nonatomic) BOOL previousAccessibilityElement;
@property(nonatomic) BOOL linkAccessibility;
@property(nonatomic,strong) NSMutableDictionary<NSNumber*,LBInlineLinkButton*>* linkButtons;
@end
@implementation LBLinkTextField
- (void)mouseDown:(NSEvent*)event {
  if (self.associationAction && self.linksEnabled) self.associationAction();
  else [super mouseDown:event];
}
- (NSView*)hitTest:(NSPoint)point {
  NSView* hit = [super hitTest:point];
  if (hit && hit != self) return hit;
  if (self.associationAction && self.linksEnabled &&
      NSPointInRect([self convertPoint:point fromView:self.superview],self.bounds)) return self;
  return hit;
}
- (void)setAttributedStringValue:(NSAttributedString*)text {
  [super setAttributedStringValue:text];
  self.needsLayout = YES;
}
- (void)setStringValue:(NSString*)text {
  [super setStringValue:text];
  self.needsLayout = YES;
}
- (void)setLinksEnabled:(BOOL)enabled {
  _linksEnabled = enabled;
  for (LBInlineLinkButton* button in self.linkButtons.allValues) button.enabled = enabled;
}
- (void)activateInlineLink:(LBInlineLinkButton*)button {
  if (self.linkAction && button.enabled) self.linkAction(button.tag);
}
- (void)layout {
  [super layout];
  using namespace ladybyte::ui::portable_detail;
  auto rect = self.bounds;
  auto geometry = appleInlineLinks(self.attributedStringValue,rect,self.isFlipped);
  if (!self.linkButtons) self.linkButtons = [NSMutableDictionary dictionary];
  bool changed = false;
  for (NSNumber* key in [self.linkButtons.allKeys copy]) {
    if (!geometry.contains(key.integerValue) || geometry[key.integerValue].rects.empty()) {
      [self.linkButtons[key] removeFromSuperview]; [self.linkButtons removeObjectForKey:key];
      changed = true;
    }
  }
  for (const auto& [index,item] : geometry) {
    if (item.rects.empty()) continue;
    NSNumber* key = @(index);
    auto* button = self.linkButtons[key];
    if (!button) {
      button = [[LBInlineLinkButton alloc] initWithFrame:NSZeroRect];
      button.title = @"";
      button.bordered = NO;
      button.transparent = YES;
      button.focusRingType = NSFocusRingTypeExterior;
      button.tag = index;
      button.target = self; button.action = @selector(activateInlineLink:);
      [button setAccessibilityRole:NSAccessibilityLinkRole];
      [self addSubview:button]; self.linkButtons[key] = button;
      changed = true;
    }
    auto bounds = linkBounds(item.rects);
    button.enabled = self.linksEnabled;
    button.frame = bounds;
    NSMutableArray* fragments = [NSMutableArray array];
    for (auto fragment : item.rects) {
      fragment.origin.x -= bounds.origin.x; fragment.origin.y -= bounds.origin.y;
      [fragments addObject:[NSValue valueWithRect:fragment]];
    }
    button.fragments = fragments;
    [button setAccessibilityLabel:[NSString stringWithUTF8String:item.label.c_str()]];
  }
  if (changed) [self.window recalculateKeyViewLoop];
  if (self.linkButtons.count && !self.linkAccessibility) {
    self.previousAccessibilityElement = [self isAccessibilityElement];
    self.linkAccessibility = YES;
    [self setAccessibilityElement:NO];
  } else if (!self.linkButtons.count && self.linkAccessibility) {
    self.linkAccessibility = NO;
    [self setAccessibilityElement:self.previousAccessibilityElement];
  }
}
@end
#endif
