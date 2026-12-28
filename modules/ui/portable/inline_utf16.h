#pragma once
#include <ladybyte/core/rich_text.h>
#include <algorithm>
#include <limits>

namespace ladybyte::ui::portable_detail {
  // Core Text indices are UTF-16 code-unit offsets, whereas RichText's
  // authored ranges are UTF-8 bytes. The input is the validated flattened
  // string (including generated bidi controls and quotes), not plain text.
  // Leave the shaped string untouched: adjacent equal-style nodes may
  // share a run, and neither ligatures nor bidi ordering should be split
  // solely to carry pointer metadata.
  inline std::vector<std::size_t> inlineUtf16Owners(std::string_view text,
      const std::vector<core::RichText::InlineRange>& ranges) {
    constexpr auto missing=std::numeric_limits<std::size_t>::max();
    std::vector<std::size_t> boundary(text.size()+1,missing);
    std::size_t units=0;
    for(std::size_t i=0;i<text.size();) {
      boundary[i]=units;
      const auto lead=static_cast<unsigned char>(text[i]);
      const std::size_t bytes=lead<0x80?1:lead<0xe0?2:lead<0xf0?3:4;
      if((lead>=0x80&&lead<0xc2)||lead>0xf4||bytes>text.size()-i)return {};
      for(std::size_t j=1;j<bytes;++j)
        if((static_cast<unsigned char>(text[i+j])&0xc0)!=0x80)return {};
      i+=bytes;units+=bytes==4?2:1;
    }
    boundary.back()=units;
    std::vector<std::size_t> result(units);
    // Ranges are postorder: parent first, then overwrite with the
    // innermost child. A surrogate pair is owned as one scalar.
    for(auto it=ranges.rbegin();it!=ranges.rend();++it) {
      if(it->start>it->end||it->end>text.size()||
          boundary[it->start]==missing||boundary[it->end]==missing)return {};
      std::fill(result.begin()+boundary[it->start],result.begin()+boundary[it->end],it->ordinal);
    }
    return result;
  }
}
