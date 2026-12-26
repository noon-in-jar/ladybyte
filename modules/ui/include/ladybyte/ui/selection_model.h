#pragma once
#include <ladybyte/ui/contract.h>

#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace ladybyte::ui::detail {
  /// Validate plain display labels before a backend sees them. Both native
  /// text layout and the DOM bridge require well-formed UTF-8 without NULs.
  inline bool validSelectionLabel(std::string_view text) {
    for (std::size_t i = 0; i < text.size();) {
      const auto lead = static_cast<unsigned char>(text[i++]);
      if (lead == 0) return false;
      if (lead < 0x80) continue;
      int count;
      unsigned code, minimum;
      if (lead >= 0xc2 && lead <= 0xdf) { count = 1; code = lead & 0x1f; minimum = 0x80; }
      else if (lead >= 0xe0 && lead <= 0xef) { count = 2; code = lead & 0x0f; minimum = 0x800; }
      else if (lead >= 0xf0 && lead <= 0xf4) { count = 3; code = lead & 0x07; minimum = 0x10000; }
      else return false;
      while (count--) {
        if (i == text.size()) return false;
        const auto next = static_cast<unsigned char>(text[i++]);
        if ((next & 0xc0) != 0x80) return false;
        code = (code << 6) | (next & 0x3f);
      }
      if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) return false;
    }
    return true;
  }

  /// Single selection owned by a control. Rendering and popup interaction
  /// remain backend responsibilities. Programmatic assignments never emit.
  class SelectionModel {
    public:
      virtual ~SelectionModel() = default;
      const std::vector<std::string>& items() const { return items_; }
      int selectedIndex() const { return selected_; }

      void setItems(std::vector<std::string> items) {
        if (items.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
          throw std::length_error("Too many combo box items");
        for (const auto& label : items)
          if (!validSelectionLabel(label)) throw std::invalid_argument("Invalid combo box label");
        const int next = selected_ < static_cast<int>(items.size()) ? selected_ : -1;
        itemsChanging(items, next);
        items_ = std::move(items);
        selected_ = next;
      }

      void setSelectedIndex(int index) {
        if (index < -1 || index >= static_cast<int>(items_.size()))
          throw std::out_of_range("Invalid combo box index");
        selectionChanging(index);
        selected_ = index;
      }

    protected:
      bool acceptUserIndex(int index) {
        if (index < 0 || index >= static_cast<int>(items_.size())) return false;
        const bool changed = selected_ != index;
        setSelectedIndex(index);
        return changed;
      }

    private:
      virtual void itemsChanging(const std::vector<std::string>&, int selected) = 0;
      virtual void selectionChanging(int) = 0;
      std::vector<std::string> items_;
      int selected_ = -1;
  };
}
