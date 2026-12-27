#pragma once
#include <ladybyte/ui/widget_types.h>
#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace ladybyte::ui::detail {
  /// One-based visible sibling index. Nested lists start their own counter.
  inline std::string listMarker(Type list, std::optional<ListStyle> selected, std::size_t ordinal) {
    if (!isList(list) || !ordinal) return {};
    auto type = selected.value_or(list == Type::Ol ? ListStyle::Decimal : ListStyle::Disc);
    switch (type) {
      case ListStyle::None: return {};
      case ListStyle::Disc: return "\xe2\x80\xa2";  // bullet
      case ListStyle::Circle: return "\xe2\x97\xa6";
      case ListStyle::Square: return "\xe2\x96\xaa";
      case ListStyle::Decimal: return std::to_string(ordinal) + ".";
      case ListStyle::DecimalLeadingZero:
        return (ordinal < 10 ? "0" : "") + std::to_string(ordinal) + ".";
      case ListStyle::LowerAlpha: case ListStyle::UpperAlpha: {
        std::string result;
        const char offset = type == ListStyle::LowerAlpha ? 'a' : 'A';
        while (ordinal) {
          --ordinal;
          result += char(offset + ordinal % 26);
          ordinal /= 26;
        }
        std::reverse(result.begin(), result.end());
        return result + ".";
      }
      case ListStyle::LowerRoman: case ListStyle::UpperRoman: {
        if (ordinal > 3999) return std::to_string(ordinal) + ".";
        static constexpr std::pair<unsigned, std::string_view> values[] = {
          {1000,"M"},{900,"CM"},{500,"D"},{400,"CD"},{100,"C"},{90,"XC"},{50,"L"},
          {40,"XL"},{10,"X"},{9,"IX"},{5,"V"},{4,"IV"},{1,"I"}
        };
        std::string result;
        for (auto [number, letters] : values) while (ordinal >= number) {
          result += letters;
          ordinal -= number;
        }
        if (type == ListStyle::LowerRoman) for (auto& ch : result) ch += 'a' - 'A';
        return result + ".";
      }
    }
    return {};
  }

  /// Conservative marker column width in ems: the actual glyph is measured
  /// by each renderer; counter growth never reduces the shared leading gutter.
  inline float listMarkerEms(Type list, std::optional<ListStyle> selected, std::size_t count) {
    const auto type = selected.value_or(list == Type::Ol ? ListStyle::Decimal : ListStyle::Disc);
    if (type == ListStyle::None) return 0;
    if (type == ListStyle::Disc || type == ListStyle::Circle || type == ListStyle::Square) return 1.5f;
    if ((type == ListStyle::LowerRoman || type == ListStyle::UpperRoman) && count <= 3999) {
      // The longest Roman number not exceeding count can precede count.
      // Each decimal place can use at most four Roman letters.
      std::size_t longest = count < 10 ? 5 : count < 100 ? 9 : count < 1000 ? 13 : 16;
      return .8f + float(longest) * .85f;
    }
    return .8f + float(listMarker(list, type, count).size()) * .85f;
  }
}
