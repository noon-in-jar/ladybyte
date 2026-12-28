#pragma once
#include <ladybyte/ui/contract.h>
#include <ladybyte/ui/input_kind.h>
#include <stdexcept>
#include <ladybyte/ui/options.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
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
      void setRequired(bool required) { if(required_ != required) { required_ = required; refreshValidation(); requiredChanged(); } }
      bool required() const { return required_; }
      /// Current value validation, independent of edit filtering and presentation.
      bool checkValidity() const {
        if (!builtInValid_) return false;
        if (!validate_) return true;
        // Only explicit validation and accepted edits run application code.
        // A callback that changes the field must not publish a stale result.
        auto alive = validationLifetime();
        const auto revision = validationRevision_;
        const auto result = validate_(value());
        if (!alive.expired() && validationRevision_ == revision) {
          const auto before = validationState();
          customValid_ = result;
          if (before != validationState()) validityChanged();
        }
        return result;
      }
      /// Read-only, callback-free snapshot used by CSS on every renderer.
      ValidationState validationState() const {
        if (!builtInValid_) return ValidationState::Invalid;
        if (!validate_) return ValidationState::Valid;
        if (!customValid_) return ValidationState::Unknown;
        return *customValid_ ? ValidationState::Valid : ValidationState::Invalid;
      }
      /// True after a committed user edit or submission attempt, until
      /// reset. Silent model assignments and explicit checkValidity do not
      /// set this flag.
      bool validationInteracted() const { return validationInteracted_; }
      void setValidationInteracted(bool interacted) {
        if(validationInteracted_==interacted)return;
        validationInteracted_=interacted;
        validityChanged();
      }
      const Datalist& suggestions() const { return suggestions_; }
      void setMaxLength(std::size_t limit) {
        if (limitLength_ == limit) return;
        limitLength_ = limit; refreshValidation();
      }
      void setValidator(Validator validate) {
        // Preserve the established rule that configuring or assigning a
        // field does not run arbitrary application validation callbacks.
        const auto before = validationState();
        validate_ = std::move(validate);
        customValid_.reset(); ++validationRevision_;
        if (before != validationState()) validityChanged();
      }

    protected:
      explicit TextControlModel(bool multiline) : multiline_(multiline), enter_(multiline) {}
      virtual void requiredChanged() {}
      virtual void validityChanged() const = 0;
      virtual std::weak_ptr<void> validationLifetime() const = 0;
      std::size_t validationRevision() const { return validationRevision_; }
      /// Called after a committed value or constraint change. An accepted
      /// edit already evaluated the custom predicate, so no repeat call.
      void refreshValidation(bool acceptedEdit = false) {
        const auto before = validationState();
        ++validationRevision_;
        builtInValid_ = validInputValue(kind_, value(), required_)
          && (!limitLength_ || graphemeCount() <= limitLength_);
        customValid_ = acceptedEdit && validate_ ? std::optional<bool>{true} : std::nullopt;
        if (before != validationState()) validityChanged();
      }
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
    private:
      bool builtInValid_ = true, validationInteracted_{};
      mutable std::optional<bool> customValid_;
      std::size_t validationRevision_{};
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
