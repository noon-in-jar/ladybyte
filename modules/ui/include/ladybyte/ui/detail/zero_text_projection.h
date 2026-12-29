#pragma once

#include <ladybyte/core/rich_text.h>
#include <ladybyte/ui/layout_types.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>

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
}
