#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/text_control_model.h>
#include <ladybyte/ui/popup.h>
#include <ladybyte/ui/detail/row_text.h>
#include <ladybyte/ui/detail/virtual_rows.h>

namespace ladybyte::ui {
  /// Single-line editor and shared interaction implementation for TextArea.
  class LB_UI_API TextInput : public Element, public detail::TextControlModel {
    public:
      /// Create an empty editable field.
      TextInput()
        : TextInput(Type::TextInput) {
      }

      /// Assign committed UTF-8. Changing the value resets history.
      void setValue(std::string) override;

      void setSuggestions(Datalist);
      bool suggestionsOpen() const { return suggestionsPopup_.isOpen(); }

      /// Current committed UTF-8, excluding composition.
      const std::string& value() const override {
        return editor_.value();
      }

      /// Borrow the editing state until destruction.
      const text::Editor& editor() const {
        return editor_;
      }

      /// Set selection in UTF-8 bytes.
      void select(std::size_t anchor, std::size_t caret) override;

      /// Hint shown while both value and composition are empty.
      void setPlaceholder(std::string value) override {
        placeholder_ = std::move(value);
        invalidateLayout();
      }

      /// Preserve selection and copy while preventing user edits.
      void setReadOnly(bool value) override;

      /// Does this editor currently accept typed text?
      bool editable() const override {
        return !readOnly_ && !state().disabled;
      }

      /// Display one bullet per grapheme and prevent copy and cut.
      void setInputKind(InputKind kind) override {
        if (kind == kind_) return;
        validateKind(kind);
        kind_ = kind;
        auto normalized = value();
        normalizeSingleLine(normalized);
        if (normalized != value()) setValue(std::move(normalized));
        else refreshValidation();
        refresh();
      }

      void setPassword(bool value) override {
        validatePassword(value);
        password_ = value;
        if (value) suggestionsPopup_.setOpen(false);
        refresh();
      }

      void arrange(Rect) override;
      void paint(graphics::Canvas&) const override;
      bool onEvent(const Input&) override;

    protected:
      explicit TextInput(Type type)
        : Element(type),
          detail::TextControlModel(type == Type::TextArea) {
        suggestionsPopup_.draw = [this](graphics::Canvas& c) { paintSuggestions(c); };
      }

      void requiredChanged() override { invalidateLayout(); }
      void validityChanged() const override { const_cast<TextInput*>(this)->invalidateLayout(); }
      std::weak_ptr<void> validationLifetime() const override { return const_cast<TextInput*>(this)->lifetime(); }
      Size measureContent(Size, text::TextLayoutEngine&) override;
      std::size_t graphemeCount() const override { return text::graphemes(value()).size() - 1; }

    private:
      Portal* controlPopup() override { return &suggestionsPopup_; }
      bool canSuggest() const;
      void openSuggestions();
      bool suggestionEvent(const Input&);
      void chooseSuggestion(int);
      void paintSuggestions(graphics::Canvas&) const;
      detail::ControlPopup suggestionsPopup_;
      detail::RowText suggestionText_;
      detail::RowViewport suggestionViewport_;
      mutable detail::RecycledRows<text::TextLayout> suggestionLayouts_;
      int suggestionHighlight_ = -1;
      float suggestionRowHeight_{};
      int suggestionRows_{};
      void refresh();
      void blink();
      void notify(bool changed, bool acceptedEdit = false);
      void insert(std::string value);
      std::size_t displayOffset(std::size_t) const;
      std::size_t logicalOffset(std::size_t) const;
      std::size_t shownCaret() const;
      text::Editor editor_;
      text::TextLayout hint_;
      std::vector<std::size_t> mask_;
      bool reveal_ = true, caretVisible_ = true;
      std::shared_ptr<int> timer_;
  };

  /// Multiline editor with optional soft wrapping.
  class TextArea final : public TextInput, public detail::TextAreaModel {
    public:
      TextArea()
        : TextInput(Type::TextArea) {
      }

      /// Wrap lines to the content width.
      void setWrap(bool value) override {
        wrap_ = value;
        invalidateLayout();
      }

      /// Insert Tab instead of navigating to the next control.
      void setAcceptTab(bool value) override {
        tab_ = value;
      }

      /// Insert a newline instead of submitting.
      void setAcceptEnter(bool value) override {
        enter_ = value;
      }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
