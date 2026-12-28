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
  // solely to carry pointer metadata. An optional generated prefix shifts
  // authored byte ranges forward; prefix and suffix UTF-16 slots remain
  // zero (owned only by the originating text host).
  inline std::vector<std::size_t> inlineUtf16Owners(std::string_view text,
      const std::vector<core::RichText::InlineRange>& ranges,std::size_t prefixBytes=0) {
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
    if(prefixBytes>text.size()||boundary[prefixBytes]==missing)return {};
    std::vector<std::size_t> result(units);
    // Ranges are postorder: parent first, then overwrite with the
    // innermost child. A surrogate pair is owned as one scalar.
    for(auto it=ranges.rbegin();it!=ranges.rend();++it) {
      if(it->start>it->end||it->end>text.size()-prefixBytes)return {};
      const auto start=prefixBytes+it->start,end=prefixBytes+it->end;
      if(boundary[start]==missing||boundary[end]==missing)return {};
      std::fill(result.begin()+boundary[start],result.begin()+boundary[end],it->ordinal);
    }
    return result;
  }
}
