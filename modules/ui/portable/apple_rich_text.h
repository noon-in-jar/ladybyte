#pragma once
// Only included from the Objective-C++ AppKit and UIKit bridges.
#include <ladybyte/core/rich_text.h>
#include <optional>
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
  inline NSAttributedString* attributedRichText(const core::RichText& rich,
      LBRichFont* base, LBRichColor* color, NSParagraphStyle* paragraph) {
    NSMutableAttributedString* result = [[NSMutableAttributedString alloc] init];
    for (const auto& run : rich.runs()) {
      NSString* text = [[NSString alloc] initWithBytes:run.text.data()
        length:run.text.size() encoding:NSUTF8StringEncoding];
      if (!text) throw std::invalid_argument("Invalid rich text UTF-8");
      const auto size = std::max<CGFloat>(1, base.pointSize * run.style.scale);
      LBRichFont* font = base;
#if defined(LB_UI_IOS)
      auto traits = base.fontDescriptor.symbolicTraits;
      if (run.style.bold) traits |= UIFontDescriptorTraitBold;
      if (run.style.italic) traits |= UIFontDescriptorTraitItalic;
      if (run.style.monospace) font = [UIFont monospacedSystemFontOfSize:size weight:UIFontWeightRegular];
      UIFontDescriptor* descriptor = [font.fontDescriptor fontDescriptorWithSymbolicTraits:traits | font.fontDescriptor.symbolicTraits];
      font = [UIFont fontWithDescriptor:(descriptor ?: font.fontDescriptor) size:size];
#else
      NSFontManager* manager = NSFontManager.sharedFontManager;
      auto traits = [manager traitsOfFont:base];
      if (run.style.bold) traits |= NSBoldFontMask;
      if (run.style.italic) traits |= NSItalicFontMask;
      if (run.style.monospace) font = [NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular];
      font = [manager convertFont:font toSize:size];
      if (traits & NSBoldFontMask) font = [manager convertFont:font toHaveTrait:NSBoldFontMask];
      if (traits & NSItalicFontMask) font = [manager convertFont:font toHaveTrait:NSItalicFontMask];
#endif
      NSMutableDictionary* attrs = [NSMutableDictionary dictionary];
      attrs[NSFontAttributeName] = font ?: base;
#if defined(LB_UI_IOS)
      attrs[NSForegroundColorAttributeName] = run.style.highlight ? UIColor.blackColor : color;
#else
      attrs[NSForegroundColorAttributeName] = run.style.highlight ? NSColor.blackColor : color;
#endif
      if (paragraph) attrs[NSParagraphStyleAttributeName] = paragraph;
      if (run.style.underline) attrs[NSUnderlineStyleAttributeName] = @(NSUnderlineStyleSingle);
      if (run.style.strike) attrs[NSStrikethroughStyleAttributeName] = @(NSUnderlineStyleSingle);
#if defined(LB_UI_IOS)
      if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = UIColor.yellowColor;
#else
      if (run.style.highlight) attrs[NSBackgroundColorAttributeName] = NSColor.yellowColor;
#endif
      if (run.style.rise) attrs[NSBaselineOffsetAttributeName] = @(run.style.rise * base.pointSize);
      [result appendAttributedString:[[NSAttributedString alloc] initWithString:text attributes:attrs]];
    }
    return result;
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
