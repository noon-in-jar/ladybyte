#pragma once

#include <ladybyte/core/rich_text.h>
#include <ladybyte/ui/layout_types.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::ui::detail {
  // Native Apple font APIs may interpret zero as "use the default size".
  // For a plain caption, keep the authored string and native view, but
  // separately project its zero glyph extent and suppress glyph drawing.
  // A rich caption may contain positive-size descendants, so this path
  // must never collapse it just because the paragraph's font is zero.
  inline std::optional<Size> plainZeroTextSize(std::optional<float> fontSize,
      std::optional<core::LineHeight> lineHeight,bool rich,std::string_view text,
      std::string_view before={},std::string_view after={}) {
    if(fontSize!=0.f||rich)return {};
    if(before.empty()&&text.empty()&&after.empty())return Size{};
    if(!lineHeight||lineHeight->kind!=core::LineHeight::Kind::Length||
       !std::isfinite(lineHeight->value)||lineHeight->value<=0)return Size{};
    // Zero advances cannot cause automatic wrapping. Only authored
    // paragraph/line separators create additional explicit line boxes.
    std::size_t lines=1;
    bool previousCR=false;
    for(auto part:{before,text,after}) {
      for(std::size_t i=0;i<part.size();++i) {
        const auto c=part[i];
        if(c=='\r')++lines;
        else if(c=='\n') {if(!previousCR)++lines;}
        else if(part.substr(i).starts_with("\xe2\x80\xa8")||
                part.substr(i).starts_with("\xe2\x80\xa9")) {
          ++lines;i+=2;
        }
        previousCR=c=='\r';
      }
    }
    const auto height=std::min(double(lines)*lineHeight->value,double(std::numeric_limits<float>::max()));
    return Size{0,float(height)};
  }
  // The host font object may be a nonzero backing font for a CSS-zero
  // paragraph. Resolve sizes from logical CSS, not from that object.
  inline std::optional<float> richRunFontSize(float paragraphSize,const core::InlineStyle& style) {
    const auto size=style.fontSize.value_or(paragraphSize*style.scale);
    if(!std::isfinite(size)||size<0)return {};
    return size;
  }

  // This optimization is deliberately restricted to a completely zero
  // paragraph with uniform line height and no ruby or link geometry.
  // A positive paragraph strut or a single positive-size descendant
  // must retain actual shaping and cannot be collapsed as one box.
  inline std::optional<Size> uniformZeroRichTextSize(float paragraphSize,
      std::optional<core::LineHeight> lineHeight,const std::vector<core::RichText::Run>& runs) {
    if(paragraphSize!=0)return {};
    std::string text;
    for(const auto& run:runs) {
      if(run.ruby||run.style.link||richRunFontSize(paragraphSize,run.style)!=0.f||
         (run.style.lineHeight&&run.style.lineHeight!=lineHeight))return {};
      text+=run.text;
    }
    return plainZeroTextSize(0,lineHeight,false,text);
  }

}
