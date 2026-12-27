#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/options.h>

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

  inline void validateDatalist(const Datalist& list) {
    if (list.options.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
      throw std::length_error("Too many datalist entries");
    for (const auto& entry : list.options) {
      if (!validSelectionLabel(entry.text) || !validSelectionLabel(entry.submittedValue())
          || entry.submittedValue().find_first_of("\r\n") != std::string::npos)
        throw std::invalid_argument("Invalid datalist option");
    }
  }

  /// Single selection owned by a control. Rendering and popup interaction
  /// remain backend responsibilities. Programmatic assignments never emit.
  class SelectionModel {
    public:
      virtual ~SelectionModel() = default;
      const std::vector<std::string>& items() const { return items_; }
      int selectedIndex() const { return selected_; }

      const Choices& options() const { return options_; }
      const ChoiceRows& choiceRows() const { return rows_; }
      std::optional<std::string> selectedValue() const {
        return selected_ < 0 ? std::nullopt : std::optional<std::string>(values_.at(selected_));
      }

      void setItems(std::vector<std::string> items) {
        Choices options;
        options.reserve(items.size());
        for (auto& label : items) options.emplace_back(Option(std::move(label)));
        setOptions(std::move(options));
      }

      void setOptions(Choices options) {
        ChoiceRows rows;
        std::vector<std::string> labels, values;
        auto append = [&](const Option& option, bool disabled, bool grouped) {
          if (!validSelectionLabel(option.text) || !validSelectionLabel(option.submittedValue()))
            throw std::invalid_argument("Invalid option label or value");
          rows.option(option.text, disabled || option.inactive, grouped);
          labels.push_back(option.text);
          values.push_back(option.submittedValue());
        };
        for (auto& item : options) {
          if (auto* option = std::get_if<Option>(&item)) append(*option, false, false);
          else {
            auto& group = std::get<Optgroup>(item);
            if (!validSelectionLabel(group.caption)) throw std::invalid_argument("Invalid group label");
            rows.group(group.caption);
            for (auto& option : group.options) append(option, group.inactive, true);
          }
        }
        const int next = selected_ < rows.count() ? selected_ : -1;
        optionsChanging(options, next);
        options_ = std::move(options);
        rows_ = std::move(rows);
        items_ = std::move(labels);
        values_ = std::move(values);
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
        if (!rows_.selectable(index)) return false;
        const bool changed = selected_ != index;
        setSelectedIndex(index);
        return changed;
      }

    private:
      virtual void optionsChanging(const Choices&, int selected) = 0;
      virtual void selectionChanging(int) = 0;
      Choices options_;
      ChoiceRows rows_;
      std::vector<std::string> items_, values_;
      int selected_ = -1;
  };
}
