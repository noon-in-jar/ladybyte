#pragma once
#include <optional>
#include <algorithm>
#include <string>
#include <variant>
#include <vector>
#include <utility>
#include <stdexcept>
#include <limits>

namespace ladybyte::ui {
  /// Contextual choice value, not a mounted widget.
  struct Option {
    std::string text;
    std::optional<std::string> valueText;
    bool inactive{};
    explicit Option(std::string label = {}) : text(std::move(label)) {}
    Option&& value(std::string v) && { valueText = std::move(v); return std::move(*this); }
    Option&& disabled(bool v = true) && { inactive = v; return std::move(*this); }
    const std::string& submittedValue() const { return valueText ? *valueText : text; }
    bool operator==(const Option&) const = default;
  };

  struct Optgroup {
    std::string caption;
    std::vector<Option> options;
    bool inactive{};
    explicit Optgroup(std::vector<Option> entries = {}) : options(std::move(entries)) {}
    Optgroup&& label(std::string v) && { caption = std::move(v); return std::move(*this); }
    Optgroup&& disabled(bool v = true) && { inactive = v; return std::move(*this); }
    bool operator==(const Optgroup&) const = default;
  };

  using Choice = std::variant<Option, Optgroup>;
  using Choices = std::vector<Choice>;

  /// Non-restricting input suggestions, owned by a TextInput.
  struct Datalist {
    std::vector<Option> options;
    explicit Datalist(std::vector<Option> entries = {}) : options(std::move(entries)) {}
    bool operator==(const Datalist&) const = default;
  };

  namespace detail {
    struct ChoiceRow {
      std::string label;
      int index = -1;
      bool disabled{};
      bool grouped{};
    };
    /// Group headings are presentation rows, never selection indices.
    class ChoiceRows {
      public:
        void group(std::string label) {
          if (rows_.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("Too many option rows");
          rows_.push_back({std::move(label), -1, true, false});
        }
        void option(std::string label, bool disabled, bool grouped = false) {
          if (rows_.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("Too many options");
          int index = static_cast<int>(indices_.size());
          indices_.push_back(static_cast<int>(rows_.size()));
          rows_.push_back({std::move(label), index, disabled, grouped});
          if (!disabled) enabled_.push_back(index);
        }
        int count() const { return static_cast<int>(indices_.size()); }
        int rowCount() const { return static_cast<int>(rows_.size()); }
        const ChoiceRow& row(int i) const { return rows_.at(i); }
        int rowFor(int index) const { return index < 0 || index >= count() ? -1 : indices_[index]; }
        const ChoiceRow& optionAt(int index) const { return row(rowFor(index)); }
        bool selectable(int i) const { return i >= 0 && i < count() && !optionAt(i).disabled; }
        int advance(int current, int delta) const {
          if (delta > 0) {
            auto next = std::upper_bound(enabled_.begin(), enabled_.end(), current);
            if (next != enabled_.end()) return *next;
          } else if (delta < 0) {
            auto next = std::lower_bound(enabled_.begin(), enabled_.end(), current);
            if (next != enabled_.begin()) return *--next;
          }
          return selectable(current) ? current : -1;
        }
        int first() const { return enabled_.empty() ? -1 : enabled_.front(); }
        int last() const { return enabled_.empty() ? -1 : enabled_.back(); }
        int initial(int selected) const { return selectable(selected) ? selected : first(); }
      private:
        std::vector<ChoiceRow> rows_;
        std::vector<int> indices_, enabled_;
    };
  }
}
