#pragma once
// Only included from the Objective-C++ AppKit and UIKit bridges.
#include <ladybyte/core/rich_text.h>
#include "inline_utf16.h"
#include <ladybyte/ui/detail/rich_css.h>
#include <optional>
#include <cmath>
#import <CoreText/CoreText.h>
#if defined(LB_UI_IOS)
#import <UIKit/UIKit.h>
using LBRichFont = UIFont;
using LBRichColor = UIColor;
#else
#import <AppKit/AppKit.h>
using LBRichFont = NSFont;
using LBRichColor = NSColor;
#endif

namespace ladybyte::ui::portable_detail {
  inline LBRichColor* richColor(core::InlineColor c) {
#if defined(LB_UI_IOS)
    return [UIColor colorWithRed:c.red/255.0 green:c.green/255.0 blue:c.blue/255.0 alpha:c.alpha/255.0];
#else
    return [NSColor colorWithSRGBRed:c.red/255.0 green:c.green/255.0 blue:c.blue/255.0 alpha:c.alpha/255.0];
#endif
  }

  inline detail::RichFontBase richFontBase(LBRichFont* font) {
#if defined(LB_UI_IOS)
    auto traits = font.fontDescriptor.symbolicTraits;
    return {static_cast<float>(font.pointSize), bool(traits & UIFontDescriptorTraitBold),
      bool(traits & UIFontDescriptorTraitItalic)};
#else
    auto traits = [NSFontManager.sharedFontManager traitsOfFont:font];
    return {static_cast<float>(font.pointSize), bool(traits & NSBoldFontMask),
      bool(traits & NSItalicFontMask)};
#endif
  }

  inline NSString* const LBInlineLinkIndex = @"LadybyteInlineLinkIndex";
  // A single, uniform attribute preserves the original shaping runs.
  // Its payload indexes the entire backing UTF-16 string, not a glyph run.
  inline NSString* const LBInlineNodeOwners = @"LadybyteInlineNodeOwners";
  inline NSAttributedString* attributedRichRuns(const std::vector<core::RichText::Run>& runs,
      LBRichFont* base, LBRichColor* color, NSParagraphStyle* paragraph) {
    NSMutableAttributedString* result = [[NSMutableAttributedString alloc] init];
    for (const auto& run : runs) {
      if (run.ruby) {
        NSMutableAttributedString* baseRow = [attributedRichRuns(run.ruby->base, base, color, paragraph) mutableCopy];
        NSAttributedString* annotation = attributedRichRuns(run.ruby->annotation, base, color, nil);
        if (baseRow.length && annotation.length) {
          // Core Text supports a real annotation over the retained base
          // range. It accepts a uniformly attributed reading; when the
          // reading contains different runs, use its first run's font/color.
          NSDictionary* first = [annotation attributesAtIndex:0 effectiveRange:nullptr];
          NSMutableDictionary* attributes = [NSMutableDictionary dictionary];
          LBRichFont* readingFont = first[NSFontAttributeName];
          LBRichColor* readingColor = first[NSForegroundColorAttributeName];
          if (readingFont) {
            CTFontRef ctFont = CTFontCreateWithName((__bridge CFStringRef)readingFont.fontName,
              readingFont.pointSize, nullptr);
            attributes[(__bridge NSString*)kCTFontAttributeName] = (__bridge id)ctFont;
            CFRelease(ctFont);
          }
          if (readingColor) attributes[(__bridge NSString*)kCTForegroundColorAttributeName] =
            (__bridge id)readingColor.CGColor;
          CTRubyAnnotationRef ruby = CTRubyAnnotationCreateWithAttributes(kCTRubyAlignmentCenter,
            kCTRubyOverhangNone, kCTRubyPositionBefore, (__bridge CFStringRef)annotation.string,
            (__bridge CFDictionaryRef)attributes);
          if (!ruby) throw std::runtime_error("Unable to create Core Text ruby annotation");
          [baseRow addAttribute:(__bridge NSString*)kCTRubyAnnotationAttributeName
            value:(__bridge id)ruby range:NSMakeRange(0, baseRow.length)];
          CFRelease(ruby);
        }
        [result appendAttributedString:baseRow];
        continue;
      }
      NSString* text = [[NSString alloc] initWithBytes:run.text.data()
        length:run.text.size() encoding:NSUTF8StringEncoding];
      if (!text) throw std::invalid_argument("Invalid rich text UTF-8");
      const auto size = std::max<CGFloat>(1, base.pointSize * run.style.scale);
      LBRichFont* font = base;
#if defined(LB_UI_IOS)
      auto traits = base.fontDescriptor.symbolicTraits;
      if (run.style.boldOverride) { if (*run.style.boldOverride) traits |= UIFontDescriptorTraitBold; else traits &= ~UIFontDescriptorTraitBold; }
      else if (run.style.bold) traits |= UIFontDescriptorTraitBold;
      if (run.style.italicOverride) { if (*run.style.italicOverride) traits |= UIFontDescriptorTraitItalic; else traits &= ~UIFontDescriptorTraitItalic; }
      else if (run.style.italic) traits |= UIFontDescriptorTraitItalic;
      if (run.style.monospace) font = [UIFont monospacedSystemFontOfSize:size weight:UIFontWeightRegular];
      else if (run.style.family) {
        NSString* family = [[NSString alloc] initWithBytes:run.style.family->data() length:run.style.family->size() encoding:NSUTF8StringEncoding];
        if (*run.style.family == "system" || *run.style.family == "system-ui")
          font = [UIFont systemFontOfSize:size];
        else font = [UIFont fontWithName:family size:size] ?: base;
      }
      UIFontDescriptor* descriptor = [font.fontDescriptor fontDescriptorWithSymbolicTraits:traits];
      font = [UIFont fontWithDescriptor:(descriptor ?: font.fontDescriptor) size:size];
#else
      NSFontManager* manager = NSFontManager.sharedFontManager;
      auto traits = [manager traitsOfFont:base];
      if (run.style.boldOverride) traits = *run.style.boldOverride ? traits | NSBoldFontMask : traits & ~NSBoldFontMask;
      else if (run.style.bold) traits |= NSBoldFontMask;
      if (run.style.italicOverride) traits = *run.style.italicOverride ? traits | NSItalicFontMask : traits & ~NSItalicFontMask;
      else if (run.style.italic) traits |= NSItalicFontMask;
      if (run.style.monospace) font = [NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular];
      else if (run.style.family) {
        NSString* family = [[NSString alloc] initWithBytes:run.style.family->data() length:run.style.family->size() encoding:NSUTF8StringEncoding];
        if (*run.style.family == "system" || *run.style.family == "system-ui") font = [NSFont systemFontOfSize:size];
        else font = [NSFont fontWithName:family size:size] ?: base;
      }
      font = [manager convertFont:font toSize:size];
      font = (traits & NSBoldFontMask) ? [manager convertFont:font toHaveTrait:NSBoldFontMask] : [manager convertFont:font toNotHaveTrait:NSBoldFontMask];
      font = (traits & NSItalicFontMask) ? [manager convertFont:font toHaveTrait:NSItalicFontMask] : [manager convertFont:font toNotHaveTrait:NSItalicFontMask];
#endif
      NSMutableDictionary* attrs = [NSMutableDictionary dictionary];
      attrs[NSFontAttributeName] = font ?: base;
#if defined(LB_UI_IOS)
      attrs[NSForegroundColorAttributeName] = run.style.foreground ? richColor(*run.style.foreground) : run.style.highlight ? UIColor.blackColor : color;
#else
      attrs[NSForegroundColorAttributeName] = run.style.foreground ? richColor(*run.style.foreground) : run.style.highlight ? NSColor.blackColor : color;
#endif
      if (paragraph) attrs[NSParagraphStyleAttributeName] = paragraph;
      if (run.style.link) attrs[LBInlineLinkIndex] = @(run.style.link - 1);
      if (run.style.underline) attrs[NSUnderlineStyleAttributeName] = @(NSUnderlineStyleSingle);
      if (run.style.strike) attrs[NSStrikethroughStyleAttributeName] = @(NSUnderlineStyleSingle);
#if defined(LB_UI_IOS)
      if (run.style.background) attrs[NSBackgroundColorAttributeName] = richColor(*run.style.background);
      else if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = UIColor.yellowColor;
#else
      if (run.style.background) attrs[NSBackgroundColorAttributeName] = richColor(*run.style.background);
      else if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = NSColor.yellowColor;
#endif
      if (run.style.rise) attrs[NSBaselineOffsetAttributeName] = @(run.style.rise * base.pointSize);
      [result appendAttributedString:[[NSAttributedString alloc] initWithString:text attributes:attrs]];
    }
    return result;
  }

  inline NSAttributedString* attributedRichText(const core::RichText& rich,
      LBRichFont* base, LBRichColor* color, NSParagraphStyle* paragraph,
      core::RichText::Resolver resolver = {}, core::InlineStyle initial = {}, bool trackInline=false,
      const detail::GeneratedTextPair& generated={}) {
    auto runs=detail::decorateRichRuns(rich.runs(true,std::move(resolver),initial),generated,initial);
    auto* text=attributedRichRuns(runs,base,color,paragraph);
    if(!trackInline||!text.length)return text;
    auto ranges=rich.inlineBaseRanges();
    if(ranges.empty())return text;
    NSData* bytes=[text.string dataUsingEncoding:NSUTF8StringEncoding];
    if(!bytes.length)return text;
    auto owners=inlineUtf16Owners(std::string_view(static_cast<const char*>(bytes.bytes),bytes.length),ranges,generated[0].text.size());
    if(owners.size()!=text.length)return text;
    NSMutableAttributedString* result=[text mutableCopy];
    [result addAttribute:LBInlineNodeOwners
      value:[NSData dataWithBytes:owners.data() length:owners.size()*sizeof(std::size_t)]
      range:NSMakeRange(0,result.length)];
    return result;
  }

  // TextKit's ordinary UILabel/NSTextField drawing is not relied on for
  // Core Text-only attributes. Use the same Core Text layout for intrinsic
  // measurement and drawing when a reading annotation is present.
  inline bool hasRuby(NSAttributedString* text) {
    for (NSUInteger i = 0; i < text.length;) {
      NSRange range;
      if ([text attribute:(__bridge NSString*)kCTRubyAnnotationAttributeName atIndex:i
            effectiveRange:&range]) return true;
      i = NSMaxRange(range);
    }
    return false;
  }

  inline bool hasInlineLink(NSAttributedString* text) {
    for (NSUInteger i = 0; i < text.length;) {
      NSRange range;
      if ([text attribute:LBInlineLinkIndex atIndex:i effectiveRange:&range]) return true;
      i = NSMaxRange(range);
    }
    return false;
  }
  inline NSData* inlineNodeOwners(NSAttributedString* text) {
    return text.length?[text attribute:LBInlineNodeOwners atIndex:0 effectiveRange:nullptr]:nil;
  }
  inline bool needsRichCoreText(NSAttributedString* text) {
    return inlineNodeOwners(text) || hasRuby(text) || hasInlineLink(text);
  }

  inline CGSize rubyTextSize(NSAttributedString* text, CGFloat width) {
    if (!text.length) return CGSizeZero;
    // Keep Core Text constraints finite even before Auto Layout has chosen a width.
    if (!std::isfinite(width) || width <= 0) width = 1000000;
    CTFramesetterRef setter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)text);
    auto size = CTFramesetterSuggestFrameSizeWithConstraints(setter, CFRangeMake(0, 0), nullptr,
      CGSizeMake(width, 1000000), nullptr);
    CFRelease(setter);
    return CGSizeMake(std::ceil(size.width), std::ceil(size.height));
  }

  inline void drawRubyText(NSAttributedString* text, CGContextRef context, CGRect bounds, bool flipped) {
    if (!text.length || !context || bounds.size.width <= 0 || bounds.size.height <= 0) return;
    const auto size = rubyTextSize(text, bounds.size.width);
    const auto height = std::min(bounds.size.height, size.height);
    if (height <= 0) return;
    CGContextSaveGState(context);
    CGContextClipToRect(context, bounds);
    CGContextTranslateCTM(context, bounds.origin.x,
      bounds.origin.y + (bounds.size.height-height)/2 + (flipped ? height : 0));
    if (flipped) CGContextScaleCTM(context, 1, -1);
    CGContextSetTextMatrix(context, CGAffineTransformIdentity);
    auto path = CGPathCreateWithRect(CGRectMake(0, 0, bounds.size.width, height), nullptr);
    auto setter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)text);
    auto frame = CTFramesetterCreateFrame(setter, CFRangeMake(0, 0), path, nullptr);
    CTFrameDraw(frame, context);
    CFRelease(frame);
    CFRelease(setter);
    CGPathRelease(path);
    CGContextRestoreGState(context);
  }

  /// Consume only rich-text operations; a failed commit leaves the old view intact.
  inline bool receiveRichText(core::RichTextReceiver& receiver, std::string_view op,
      std::string_view data, std::optional<core::RichText>& current) {
    if (op == "richBegin") receiver.begin();
    else if (op == "richOpen") receiver.open(data);
    else if (op == "richText") receiver.text(data);
    else if (op == "richAttr") {
      const auto split = data.find('\n');
      if (split == data.npos) throw std::invalid_argument("Invalid inline attribute");
      receiver.attribute(data.substr(0, split), data.substr(split + 1));
    } else if (op == "richClose") receiver.close();
    else if (op == "richCommit") current = receiver.finish();
    else return false;
    return true;
  }
}


// Link-aware native labels may subclass these, sharing ruby drawing and measurement.
#if defined(LB_UI_IOS)
@interface LBRubyLabel : UILabel
@end
#else
@interface LBRubyTextField : NSTextField
@end
#endif
