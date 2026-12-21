#pragma once
#include <ladybyte/ui/element.h>

namespace ladybyte::ui {
  /// A committed user edit. Programmatic assignments are silent.
  struct TextChanged final : core::Event {
      explicit TextChanged(std::string text)
        : value(std::move(text)) {
      }

      std::string value;
  };

  /// Enter requested submission instead of a line break.
  struct Submitted final : core::Event {
      explicit Submitted(std::string text)
        : value(std::move(text)) {
      }

      std::string value;
  };

  /// Single-line editor and shared interaction implementation for TextArea.
  class LB_UI_API TextInput : public Element {
    public:
      using ChangeEvent = TextChanged;
      using Validator = std::function<bool(std::string_view)>;

      /// Create an empty editable field.
      TextInput()
        : TextInput(Type::TextInput) {
      }

      /// Assign committed UTF-8. Changing the value resets history.
      void setValue(std::string);

      /// Current committed UTF-8, excluding composition.
      const std::string& value() const {
        return editor_.value();
      }

      /// Borrow the editing state until destruction.
      const text::Editor& editor() const {
        return editor_;
      }

      /// Set selection in UTF-8 bytes.
      void select(std::size_t anchor, std::size_t caret);

      /// Hint shown while both value and composition are empty.
      void setPlaceholder(std::string value) {
        placeholder_ = std::move(value);
        invalidateLayout();
      }

      /// Preserve selection and copy while preventing user edits.
      void setReadOnly(bool value);

      /// Does this editor currently accept typed text?
      bool editable() const {
        return !readOnly_ && !state().disabled;
      }

      /// Display one bullet per grapheme and prevent copy and cut.
      void setPassword(bool value) {
        password_ = value;
        refresh();
      }

      /// Maximum graphemes accepted in user edits. Zero removes the limit.
      void setMaxLength(std::size_t limit) {
        limitLength_ = limit;
      }

      /// Validate the complete candidate before a user edit.
      void setValidator(Validator validate) {
        validate_ = std::move(validate);
      }

      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      explicit TextInput(Type type)
        : Element(type),
          multiline_(type == Type::TextArea),
          enter_(multiline_) {
      }

      Size measureContent(Size, text::TextLayoutEngine&) override;
      bool multiline_, enter_, tab_{}, wrap_{};

    private:
      void refresh();
      void blink();
      void notify(bool changed);
      void insert(std::string value);
      std::size_t displayOffset(std::size_t) const;
      std::size_t logicalOffset(std::size_t) const;
      std::size_t shownCaret() const;
      text::Editor editor_;
      std::string placeholder_;
      text::TextLayout hint_;
      Validator validate_;
      std::size_t limitLength_{};
      std::vector<std::size_t> mask_;
      bool readOnly_{}, password_{}, reveal_ = true, caretVisible_ = true;
      std::shared_ptr<int> timer_;
  };

  /// Multiline editor with optional soft wrapping.
  class TextArea final : public TextInput {
    public:
      TextArea()
        : TextInput(Type::TextArea) {
      }

      /// Wrap lines to the content width.
      void setWrap(bool value) {
        wrap_ = value;
        invalidateLayout();
      }

      /// Insert Tab instead of navigating to the next control.
      void setAcceptTab(bool value) {
        tab_ = value;
      }

      /// Insert a newline instead of submitting.
      void setAcceptEnter(bool value) {
        enter_ = value;
      }
  };
}  // namespace ladybyte::ui
