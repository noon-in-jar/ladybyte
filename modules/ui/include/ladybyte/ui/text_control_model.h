#pragma once
#include <ladybyte/ui/contract.h>

#include <algorithm>
#include <functional>
#include <string_view>

namespace ladybyte::ui::detail {
  /// Common imperative text-control contract. Native Editor and browser DOM
  /// own presentation/selection; validation configuration and event types
  /// have a single definition.
  class TextControlModel {
    public:
      using ChangeEvent = TextChanged;
      using Validator = std::function<bool(std::string_view)>;
      virtual ~TextControlModel() = default;
      virtual void setValue(std::string) = 0;
      virtual const std::string& value() const = 0;
      virtual void select(std::size_t anchor, std::size_t caret) = 0;
      virtual void setPlaceholder(std::string) = 0;
      virtual void setReadOnly(bool) = 0;
      virtual bool editable() const = 0;
      virtual void setPassword(bool) = 0;
      void setMaxLength(std::size_t limit) { limitLength_ = limit; }
      void setValidator(Validator validate) { validate_ = std::move(validate); }

    protected:
      explicit TextControlModel(bool multiline) : multiline_(multiline), enter_(multiline) {}
      void normalizeSingleLine(std::string& value) const {
        if (!multiline_) {
          std::erase_if(value, [](char c) { return c == '\r' || c == '\n'; });
        }
      }
      bool multiline_, enter_, tab_{}, wrap_{};
      std::string placeholder_;
      Validator validate_;
      std::size_t limitLength_{};
      bool readOnly_{}, password_{};
  };

  /// Shared multiline editor settings, with renderer-specific layout updates.
  class TextAreaModel {
    public:
      virtual ~TextAreaModel() = default;
      virtual void setWrap(bool) = 0;
      virtual void setAcceptTab(bool) = 0;
      virtual void setAcceptEnter(bool) = 0;
  };
}  // namespace ladybyte::ui::detail
