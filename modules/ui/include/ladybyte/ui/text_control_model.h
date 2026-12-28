#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/input_kind.h>
#include <stdexcept>
#include <ladybyte/ui/options.h>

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
      /// Single-line semantic kind. Editors still permit incomplete drafts.
      virtual void setInputKind(InputKind) = 0;
      bool password() const { return password_; }
      bool readOnly() const { return readOnly_; }
      bool hasPlaceholder() const { return !placeholder_.empty(); }
      InputKind inputKind() const { return kind_; }
      void setRequired(bool required) { if(required_ != required) { required_ = required; requiredChanged(); } }
      bool required() const { return required_; }
      /// Current value validation, independent of edit filtering and presentation.
      bool checkValidity() const {
        return validInputValue(kind_, value(), required_)
          && (!limitLength_ || graphemeCount() <= limitLength_)
          && (!validate_ || validate_(value()));
      }
      const Datalist& suggestions() const { return suggestions_; }
      void setMaxLength(std::size_t limit) { limitLength_ = limit; }
      void setValidator(Validator validate) { validate_ = std::move(validate); }

    protected:
      explicit TextControlModel(bool multiline) : multiline_(multiline), enter_(multiline) {}
      virtual void requiredChanged() {}
      virtual std::size_t graphemeCount() const = 0;
      void validateKind(InputKind kind) const {
        if (inputKindName(kind).empty() || (multiline_ && kind != InputKind::Text))
          throw std::invalid_argument("Unsupported input kind for editor");
        if (password_ && kind != InputKind::Text)
          throw std::invalid_argument("Password requires a plain text editor");
        if (isTemporalInput(kind) && !validInputValue(kind, value()))
          throw std::invalid_argument("Use an ISO temporal value or clear the editor before changing kind");
      }
      void validatePassword(bool value) const {
        if (value && kind_ != InputKind::Text)
          throw std::invalid_argument("Password requires a plain text editor");
      }
      void validateAssignedValue(std::string_view value) const {
        if (isTemporalInput(kind_) && !validInputValue(kind_, value))
          throw std::invalid_argument("Expected a valid ISO temporal value");
      }
      InputKind kind_ = InputKind::Text;
      bool required_{};
      void normalizeSingleLine(std::string& value) const {
        if (!multiline_) {
          std::erase_if(value, [](char c) { return c == '\r' || c == '\n'; });
          if (kind_ == InputKind::Email || kind_ == InputKind::Url) {
            constexpr std::string_view space = " \t\f";
            const auto first = value.find_first_not_of(space);
            if (first == std::string::npos) value.clear();
            else value = value.substr(first, value.find_last_not_of(space) - first + 1);
          }
        }
      }
      Datalist suggestions_;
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
