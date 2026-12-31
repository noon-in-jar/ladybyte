#pragma once
#include "apple_font_metrics.h"
// Only included from the Objective-C++ AppKit and UIKit bridges.
#include <ladybyte/core/rich_text.h>
#include "inline_utf16.h"
#include <ladybyte/ui/detail/rich_css.h>
#include <ladybyte/ui/detail/zero_text_projection.h>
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

  inline LBRichFont* richStyledFont(LBRichFont* base,const core::InlineStyle& style,CGFloat size) {
    LBRichFont* font=base;
#if defined(LB_UI_IOS)
      auto traits = base.fontDescriptor.symbolicTraits;
      if (style.boldOverride) { if (*style.boldOverride) traits |= UIFontDescriptorTraitBold; else traits &= ~UIFontDescriptorTraitBold; }
      else if (style.bold) traits |= UIFontDescriptorTraitBold;
      if (style.italicOverride) { if (*style.italicOverride) traits |= UIFontDescriptorTraitItalic; else traits &= ~UIFontDescriptorTraitItalic; }
      else if (style.italic) traits |= UIFontDescriptorTraitItalic;
      if (style.monospace) font = [UIFont monospacedSystemFontOfSize:size weight:UIFontWeightRegular];
      else if (style.family) {
        NSString* family = [[NSString alloc] initWithBytes:style.family->data() length:style.family->size() encoding:NSUTF8StringEncoding];
        if (*style.family == "system" || *style.family == "system-ui" || *style.family=="sans-serif")
          font = [UIFont systemFontOfSize:size];
        else font = [UIFont fontWithName:family size:size] ?: base;
      }
      UIFontDescriptor* descriptor = [font.fontDescriptor fontDescriptorWithSymbolicTraits:traits];
      font = [UIFont fontWithDescriptor:(descriptor ?: font.fontDescriptor) size:size];
#else
      NSFontManager* manager = NSFontManager.sharedFontManager;
      auto traits = [manager traitsOfFont:base];
      if (style.boldOverride) traits = *style.boldOverride ? traits | NSBoldFontMask : traits & ~NSBoldFontMask;
      else if (style.bold) traits |= NSBoldFontMask;
      if (style.italicOverride) traits = *style.italicOverride ? traits | NSItalicFontMask : traits & ~NSItalicFontMask;
      else if (style.italic) traits |= NSItalicFontMask;
      if (style.monospace) font = [NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular];
      else if (style.family) {
        NSString* family = [[NSString alloc] initWithBytes:style.family->data() length:style.family->size() encoding:NSUTF8StringEncoding];
        if (*style.family == "system" || *style.family == "system-ui" || *style.family=="sans-serif") font = [NSFont systemFontOfSize:size];
        else font = [NSFont fontWithName:family size:size] ?: base;
      }
      font = [manager convertFont:font toSize:size];
      font = (traits & NSBoldFontMask) ? [manager convertFont:font toHaveTrait:NSBoldFontMask] : [manager convertFont:font toNotHaveTrait:NSBoldFontMask];
      font = (traits & NSItalicFontMask) ? [manager convertFont:font toHaveTrait:NSItalicFontMask] : [manager convertFont:font toNotHaveTrait:NSItalicFontMask];
#endif
    return font?:base;
  }

  // CSS unitless numbers are multiples of font size, not Cocoa's
  // lineHeightMultiple (which multiplies the natural font line height).
  inline bool hasExplicitLineHeight(const std::optional<text::LineHeight>& line) {
    return line&&line->kind!=text::LineHeight::Kind::Normal;
  }
  inline void paragraphLineHeight(NSMutableParagraphStyle* paragraph,
      const std::optional<text::LineHeight>& line,CGFloat size,bool mixedRuns) {
    if(!hasExplicitLineHeight(line))return;
    const auto value=detail::resolveLineHeight(line,float(size),{});
    // Cocoa treats a zero min/max as unrestricted. Keep zero in the CSS
    // computed reference, rather than inventing a native positive height.
    if(!value||*value<=0)return;
    paragraph.minimumLineHeight=*value;
    // Rich paragraphs can contain larger text or ruby; allow native line
    // boxes to expand for these mixed runs rather than clipping the text.
    if(!mixedRuns)paragraph.maximumLineHeight=*value;
  }

  inline detail::RichFontBase richFontBase(LBRichFont* font) {
#if defined(LB_UI_IOS)
    auto traits=font.fontDescriptor.symbolicTraits;
    detail::RichFontBase base{static_cast<float>(font.pointSize),bool(traits&UIFontDescriptorTraitBold),bool(traits&UIFontDescriptorTraitItalic)};
#else
    auto traits=[NSFontManager.sharedFontManager traitsOfFont:font];
    detail::RichFontBase base{static_cast<float>(font.pointSize),bool(traits&NSBoldFontMask),bool(traits&NSItalicFontMask)};
#endif
    base.measure=[font](const text::FontDescriptor& descriptor) {
      core::InlineStyle style;
      if(!descriptor.family.empty())style.family=descriptor.family;
      style.monospace=descriptor.family=="monospace";
      style.boldOverride=descriptor.bold;style.italicOverride=descriptor.italic;
      if(descriptor.size==0)return detail::cssFontMetrics({},0.f);
      auto selected=richStyledFont(font,style,descriptor.size);
      auto measured=appleFontMetrics((__bridge CFStringRef)selected.fontName,selected.pointSize);
      if(selected.xHeight>0)measured.xHeight=float(selected.xHeight);
      if(selected.capHeight>0)measured.capHeight=float(selected.capHeight);
      return detail::cssFontMetrics(measured,descriptor.size);
    };
    return base;
  }

  inline NSString* const LBInlineNodeOwners = @"LadybyteInlineNodeOwners";
  inline NSString* const LBZeroGlyphRun = @"LadybyteZeroGlyphRun";
  inline NSAttributedString* attributedRichRuns(const std::vector<core::RichText::Run>& runs,
      LBRichFont* base, LBRichColor* color, NSParagraphStyle* paragraph,float paragraphSize) {
    NSMutableAttributedString* result = [[NSMutableAttributedString alloc] init];
    for (const auto& run : runs) {
      if (run.ruby) {
        NSMutableAttributedString* baseRow = [attributedRichRuns(run.ruby->base, base, color, paragraph,paragraphSize) mutableCopy];
        NSAttributedString* annotation = attributedRichRuns(run.ruby->annotation, base, color, nil,paragraphSize);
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
      const auto requested=detail::richRunFontSize(paragraphSize,run.style);
      if(!requested)throw std::invalid_argument("Invalid rich font size");
      const bool zero=*requested==0;
      // Apple cannot represent a real zero simply by passing 0 to its
      // font factory. Keep the original attributed text and a nonpainted
      // backing font for zero runs. Uniform zero paragraphs bypass native
      // measurement/drawing entirely; mixed-run zero advances still need
      // native TextKit/CoreText verification.
      const CGFloat size=zero?1:*requested;
      LBRichFont* font=richStyledFont(base,run.style,size);
      NSMutableDictionary* attrs = [NSMutableDictionary dictionary];
      attrs[NSFontAttributeName] = font ?: base;
#if defined(LB_UI_IOS)
      attrs[NSForegroundColorAttributeName] = run.style.foreground ? richColor(*run.style.foreground) : run.style.highlight ? UIColor.blackColor : color;
#else
      attrs[NSForegroundColorAttributeName] = run.style.foreground ? richColor(*run.style.foreground) : run.style.highlight ? NSColor.blackColor : color;
#endif
      if (paragraph) attrs[NSParagraphStyleAttributeName] = paragraph;
      if (run.style.link) attrs[LBInlineLinkIndex] = @(run.style.link - 1);
      if (!zero&&run.style.underline) attrs[NSUnderlineStyleAttributeName] = @(NSUnderlineStyleSingle);
      if (!zero&&run.style.strike) attrs[NSStrikethroughStyleAttributeName] = @(NSUnderlineStyleSingle);
#if defined(LB_UI_IOS)
      if (run.style.background) attrs[NSBackgroundColorAttributeName] = richColor(*run.style.background);
      else if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = UIColor.yellowColor;
#else
      if (run.style.background) attrs[NSBackgroundColorAttributeName] = richColor(*run.style.background);
      else if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = NSColor.yellowColor;
#endif
      if(zero) {
        attrs[LBZeroGlyphRun]=@YES;
        attrs[NSForegroundColorAttributeName]=richColor({0,0,0,0});
        [attrs removeObjectForKey:NSBackgroundColorAttributeName];
      } else if (run.style.rise) attrs[NSBaselineOffsetAttributeName] = @(run.style.rise * paragraphSize);
      [result appendAttributedString:[[NSAttributedString alloc] initWithString:text attributes:attrs]];
    }
    return result;
  }

  inline NSAttributedString* attributedRichText(const core::RichText& rich,
      LBRichFont* base, LBRichColor* color, NSParagraphStyle* paragraph,
      core::RichText::Resolver resolver = {}, core::InlineStyle initial = {}, bool trackInline=false,
      const detail::GeneratedTextPair& generated={},std::optional<float> logicalSize={},
      std::optional<text::LineHeight> logicalLineHeight={},std::optional<Size>* uniformZero=nullptr,
      std::optional<core::InlineStyle> generatedInitial={}) {
    const auto paragraphSize=logicalSize.value_or(float(base.pointSize));
    if(paragraphSize==0)initial.fontSize=0.f;
    auto runs=detail::decorateRichRuns(rich.runs(true,std::move(resolver),initial),generated,generatedInitial.value_or(initial));
    if(uniformZero)*uniformZero=detail::uniformZeroRichTextSize(paragraphSize,logicalLineHeight,runs);
    auto* text=attributedRichRuns(runs,base,color,paragraph,paragraphSize);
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
- (void)setPlainZeroText:(BOOL)active height:(CGFloat)height;
@end
#else
@interface LBRubyTextField : NSTextField
- (void)setPlainZeroText:(BOOL)active height:(CGFloat)height;
@end
#endif
