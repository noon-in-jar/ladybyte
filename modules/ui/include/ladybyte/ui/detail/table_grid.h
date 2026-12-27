#pragma once
#include <ladybyte/ui/widget_types.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace ladybyte::ui::detail {
  /// Validate ordered HTML table structure. Direct rows and Tbody sections are
  /// mutually exclusive; one caption/head/foot, in canonical order.
  inline bool validTableChildren(const std::vector<Type>& children) {
    int phase = 0;
    bool caption = false, head = false, foot = false, direct = false, body = false;
    for (auto type : children) {
      switch (type) {
        case Type::Caption:
          if (caption || phase != 0) return false;
          caption = true; break;
        case Type::Colgroup:
          if (phase > 1) return false;
          phase = 1; break;
        case Type::Thead:
          if (head || phase > 2) return false;
          head = true; phase = 2; break;
        case Type::Tbody:
          if (direct || phase > 3) return false;
          body = true; phase = 3; break;
        case Type::Tr:
          if (body || phase > 3) return false;
          direct = true; phase = 3; break;
        case Type::Tfoot:
          if (foot) return false;
          foot = true; phase = 4; break;
        default: return false;
      }
    }
    return true;
  }
  inline void validateTableSpan(int span) {
    if (span < 1 || span > 1000) throw std::invalid_argument("Table span must be 1..1000");
  }
  inline bool validHeaderScope(std::string_view value) {
    return value.empty() || value == "row" || value == "col" || value == "rowgroup" || value == "colgroup";
  }
  template<class Node, class Kind, class Children, class Visible, class Span>
  std::size_t tableColumns(Node table, Kind kind, Children children, Visible visible, Span span) {
    std::size_t count = 0, explicitCount = 0;
    const auto row = [&](Node r) {
      if (!visible(r)) return;
      std::size_t n = 0;
      for (auto cell : children(r)) if (visible(cell) && isTableCell(kind(cell))) n += span(cell);
      count = std::max(count,n);
    };
    for (auto child : children(table)) {
      if (!visible(child)) continue;
      if (kind(child) == Type::Tr) row(child);
      else if (isTableSection(kind(child))) for (auto r : children(child)) row(r);
      else if (kind(child) == Type::Colgroup) {
        const auto cols = children(child);
        if (cols.empty()) explicitCount += span(child);
        else for (auto col : cols) if (visible(col)) explicitCount += span(col);
      }
    }
    return std::max<std::size_t>(1,std::max(count,explicitCount));
  }
  struct TableTrack { float x{}, width{}; };
  /// Fixed equal-width logical tracks. A span occupies consecutive tracks.
  /// RTL reverses track positions, never the underlying row order.
  inline TableTrack tableTrack(float width, std::size_t columns, std::size_t start, std::size_t span, bool rtl) {
    if (!columns || start >= columns || span == 0 || span > columns-start || !std::isfinite(width) || width < 0)
      throw std::invalid_argument("Invalid table track");
    const auto unit = width / static_cast<float>(columns);
    const auto left = unit * static_cast<float>(rtl ? columns-start-span : start);
    return {left,unit * static_cast<float>(span)};
  }
}
