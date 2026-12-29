#pragma once
#import <CoreText/CoreText.h>
#include <ladybyte/text.h>
#include <cmath>

namespace ladybyte::ui::portable_detail {
  // The host chooses the actual styled platform font first. A CTFont
  // with its PostScript name and point size preserves the selected face;
  // fallback glyph selection uses CoreText's own font cascade.
  inline text::FontMetrics appleFontMetrics(CFStringRef name,CGFloat size) {
    text::FontMetrics metrics;
    if(!name||!std::isfinite(size)||size<=0)return metrics;
    CTFontRef font=CTFontCreateWithName(name,size,nullptr);
    if(!font)return metrics;
    auto positive=[](CGFloat value)->std::optional<float> {
      return std::isfinite(value)&&value>0?std::optional(float(value)):std::nullopt;
    };
    metrics.xHeight=positive(CTFontGetXHeight(font));
    metrics.capHeight=positive(CTFontGetCapHeight(font));
    metrics.ascent=positive(CTFontGetAscent(font));
    const auto descent=CTFontGetDescent(font);
    if(std::isfinite(descent)&&descent>=0)metrics.descent=float(descent);
    metrics.naturalLineHeight=positive(CTFontGetAscent(font)+descent+CTFontGetLeading(font));
    auto advance=[&](UniChar character)->std::optional<float> {
      CGGlyph glyph{};
      CTFontRef selected=font;
      CFStringRef sample=nullptr;
      CTFontRef fallback=nullptr;
      if(!CTFontGetGlyphsForCharacters(font,&character,&glyph,1)||!glyph) {
        sample=CFStringCreateWithCharacters(kCFAllocatorDefault,&character,1);
        if(sample)fallback=CTFontCreateForString(font,sample,CFRangeMake(0,1));
        selected=fallback;
        glyph=0;
        if(selected)CTFontGetGlyphsForCharacters(selected,&character,&glyph,1);
      }
      std::optional<float> result;
      if(selected&&glyph) {
        CGSize delta{};
        CTFontGetAdvancesForGlyphs(selected,kCTFontOrientationHorizontal,&glyph,&delta,1);
        if(std::isfinite(delta.width)&&delta.width>=0)result=float(delta.width);
      }
      if(fallback)CFRelease(fallback);
      if(sample)CFRelease(sample);
      return result;
    };
    metrics.zeroAdvance=advance('0');
    metrics.ideographicAdvance=advance(0x6C34);
    CFRelease(font);
    return metrics;
  }
}
