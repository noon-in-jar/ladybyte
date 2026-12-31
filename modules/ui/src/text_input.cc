#include "forced_palette_access.h"
#include <ladybyte/ui/form.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/text_input.h>
#include <ladybyte/ui/selection_model.h>

#include <algorithm>
#include <cmath>

#include "control_keys.h"

namespace ladybyte::ui {
  void TextInput::setSuggestions(Datalist entries) {
    if (multiline_ && !entries.options.empty()) throw std::invalid_argument("Datalist requires TextInput");
    detail::validateDatalist(entries);
    if (entries == suggestions_) return;
    suggestionsPopup_.setOpen(false);
    suggestions_ = std::move(entries);
    suggestionLayouts_.clear();
    suggestionViewport_.scrollTo(0);
    invalidateLayout();
  }

  bool TextInput::canSuggest() const {
    return editable() && !multiline_ && !password_ && editor_.preedit().empty()
      && !suggestions_.options.empty();
  }

  void TextInput::openSuggestions() {
    if (!canSuggest() || !suggestionRows_) return;
    suggestionHighlight_ = -1;
    auto& entries = suggestions_.options;
    for (std::size_t i = 0; i < entries.size(); ++i)
      if (!entries[i].inactive) { suggestionHighlight_ = static_cast<int>(i); break; }
    if (suggestionHighlight_ >= 0) suggestionViewport_.reveal(suggestionHighlight_);
    suggestionsPopup_.setOpen(true);
    invalidatePaint();
  }

  void TextInput::chooseSuggestion(int index) {
    if (!canSuggest() || index < 0 || index >= static_cast<int>(suggestions_.options.size())
        || suggestions_.options[index].inactive) return;
    auto candidate = suggestions_.options[index].submittedValue();
    if (isTemporalInput(kind_) && !validInputValue(kind_, candidate)) return;
    suggestionsPopup_.dismiss(DismissReason::Selection);
    auto anchor = editor_.anchor(), caret = editor_.caret();
    editor_.select(0, value().size());
    if (candidate == value()) { editor_.select(candidate.size(), candidate.size()); refresh(); return; }
    const auto revision=validationRevision();
    auto changed = editor_.replace(candidate, limitLength_, validate_);
    if (!changed) editor_.select(anchor, caret);
    notify(changed, revision==validationRevision());
  }

  bool TextInput::suggestionEvent(const Input& e) {
    if (e.action == Action::Blur || e.action == Action::Cancel || !canSuggest()) {
      suggestionsPopup_.setOpen(false);
      return false;
    }
    bool open = suggestionsOpen();
    if (e.action == Action::KeyDown && e.key == detail::down && !open) {
      openSuggestions();
      return suggestionsOpen();
    }
    if (e.action == Action::Down && bounds_.contains(e.position)
        && e.position.x >= bounds_.x + bounds_.width - 18) {
      if (open) suggestionsPopup_.setOpen(false); else openSuggestions();
      return true;
    }
    if (!open) return false;
    if (e.action == Action::KeyDown) {
      if (e.key == 27) { suggestionsPopup_.setOpen(false); return true; }
      if (e.key == 13) { if (!e.repeat) chooseSuggestion(suggestionHighlight_); return true; }
      if (e.key == detail::up || e.key == detail::down) {
        const int direction = e.key == detail::down ? 1 : -1;
        for (int i = suggestionHighlight_ + direction; i >= 0 && i < static_cast<int>(suggestions_.options.size()); i += direction) {
          if (!suggestions_.options[i].inactive) {
            suggestionHighlight_ = i; suggestionViewport_.reveal(i); invalidatePaint(); break;
          }
        }
        return true;
      }
    }
    if (e.action == Action::Wheel) {
      suggestionViewport_.scrollTo(suggestionViewport_.offset() + (e.delta.y > 0 ? 1 : -1) * suggestionRowHeight_);
      invalidatePaint();
      return true;
    }
    const auto popup = suggestionsPopup_.bounds();
    if ((e.action == Action::Down || e.action == Action::Up || e.action == Action::Move) && popup.contains(e.position)) {
      auto index = suggestionViewport_.at(suggestionViewport_.offset() + e.position.y - popup.y);
      if (index < suggestions_.options.size() && !suggestions_.options[index].inactive) {
        if (e.action == Action::Up) chooseSuggestion(static_cast<int>(index));
        else if (e.action == Action::Move) { suggestionHighlight_ = static_cast<int>(index); invalidatePaint(); }
      }
      return true;
    }
    if (e.action == Action::Text || e.action == Action::Composition || e.action == Action::KeyDown || e.action == Action::Down)
      suggestionsPopup_.setOpen(false);
    return false;
  }

  void TextInput::paintSuggestions(graphics::Canvas& c) const {
    if (!suggestionsOpen() || !suggestionText_ || !context_) return;
    const auto popup = suggestionsPopup_.bounds();
    auto& theme = context_->theme();
    const auto s=style();
    const auto* forced=detail::ForcedPaletteAccess::automatic(context_,s);
    using C=detail::SystemColor;
    c.save();
    c.clipRect(popup);
    c.drawRect(popup, {forced?*forced->get(C::Field):
      theme.palette ? theme.palette->surfaceContainer : theme.button.background});
    auto range = suggestionViewport_.visible();
    suggestionLayouts_.retain(range);
    for (auto index = range.first; index < range.end; ++index) {
      const auto& entry = suggestions_.options[index];
      auto& label = suggestionLayouts_.get(index, [&](auto i) {
        const auto& value = suggestions_.options[i];
        return suggestionText_.shape(value.text.empty() ? value.submittedValue() :
          (value.text == value.submittedValue() ? value.text : value.submittedValue() + " — " + value.text));
      });
      float y = popup.y + float(suggestionViewport_.start(index) - suggestionViewport_.offset());
      const bool highlighted=static_cast<int>(index)==suggestionHighlight_&&(!forced||!entry.inactive);
      if (highlighted)c.drawRect({popup.x,y,popup.width,suggestionRowHeight_},
        {forced?*forced->get(C::Highlight):theme.pressed});
      auto color=s.foreground;
      if(forced)color=*forced->get(entry.inactive?C::GrayText:highlighted?C::HighlightText:C::FieldText);
      else if(entry.inactive)color.alpha/=2;
      c.drawText(label, {popup.x + 8, y + (suggestionRowHeight_ - label.size.height) / 2}, color);
    }
    c.restore();
  }

  void TextInput::setValue(std::string value) {
    normalizeSingleLine(value);
    if (value != editor_.value()) {
      validateAssignedValue(value);
      editor_.reset(std::move(value));
      refreshValidation();
      refresh();
    }
  }

  void TextInput::setReadOnly(bool value) {
    readOnly_ = value;
    if (value) {
      suggestionsPopup_.setOpen(false);
      editor_.compose({});
    }
    refresh();
  }

  void TextInput::select(std::size_t anchor, std::size_t caret) {
    editor_.select(anchor, caret);
    refresh();
  }

  void TextInput::refresh() {
    reveal_ = caretVisible_ = true;
    invalidateLayout();
  }

  void TextInput::blink() {
    if (!context_ || !context_->schedule || !isFocused()) {
      return;
    }
    timer_ = std::make_shared<int>();
    context_->schedule(std::chrono::milliseconds(500), [this, token = std::weak_ptr(timer_)] {
      if (token.expired()) {
        return;
      }
      caretVisible_ = !caretVisible_;
      invalidatePaint();
      blink();
    });
  }

  void TextInput::notify(bool changed, bool acceptedEdit) {
    refresh();
    if (changed) {
      refreshValidation(acceptedEdit);
      setValidationInteracted(true);
      events.publish(TextChanged{value()});
    }
  }

  void TextInput::insert(std::string text) {
    if (!editable()) {
      return;
    }
    normalizeSingleLine(text);
    editor_.compose({});
    const auto revision=validationRevision();
    const auto changed=editor_.replace(text, limitLength_, validate_);
    notify(changed, revision==validationRevision());
  }

  Size TextInput::measureContent(Size max, text::TextLayoutEngine& engine) {
    auto shown = value();
    if (!editor_.preedit().empty()) {
      shown.replace(std::min(editor_.anchor(), editor_.caret()),
        editor_.selected().size(),
        editor_.preedit());
    }
    mask_.clear();
    if (password_) {
      mask_ = text::graphemes(shown);
      shown.clear();
      for (std::size_t i = 1; i < mask_.size(); ++i) {
        shown += "•";
      }
    }
    float width = wrap_ && std::isfinite(max.width) ? max.width : -1;
    auto font = style().font;
    layout_ = engine.layout(shown, font, width);
    hint_ = shown.empty() && !placeholder_.empty() ? engine.layout(placeholder_, font, width)
                                                   : text::TextLayout{};
    if (!suggestions_.options.empty() && !suggestionText_.matches(engine, font)) {
      suggestionText_.reset(engine, font);
      suggestionLayouts_.clear();
      suggestionRowHeight_ = std::max(24.f, engine.layout("M", font).size.height + 8);
    }
    if (!suggestions_.options.empty())
      suggestionViewport_.fixed(suggestions_.options.size(), suggestionRowHeight_);
    scrolling_ = true;
    scrollingX_.reset();
    scrollingY_.reset();
    return {std::max(layout_.size.width + 1, hint_.size.width) + (!suggestions_.options.empty() && !password_ ? 18.f : 0.f),
      std::max(layout_.size.height, hint_.size.height)};
  }

  std::size_t TextInput::displayOffset(std::size_t offset) const {
    if (mask_.empty()) {
      return offset;
    }
    return (std::ranges::lower_bound(mask_, offset) - mask_.begin()) * (sizeof("•") - 1);
  }

  std::size_t TextInput::logicalOffset(std::size_t offset) const {
    if (mask_.empty()) {
      return offset;
    }
    return mask_[std::min(offset / (sizeof("•") - 1), mask_.size() - 1)];
  }

  std::size_t TextInput::shownCaret() const {
    return displayOffset(editor_.preedit().empty()
        ? editor_.caret()
        : std::min(editor_.caret(), editor_.anchor()) + editor_.preedit().size());
  }

  void TextInput::arrange(Rect bounds) {
    Element::arrange(bounds);
    if (context_ && suggestionRowHeight_ > 0 && !suggestions_.options.empty()) {
      float available = std::max(bounds.y, context_->viewport().height - bounds.y - bounds.height);
      suggestionRows_ = std::min<int>(std::min<std::size_t>(8, suggestions_.options.size()),
                                     std::max(0, static_cast<int>(available / suggestionRowHeight_)));
      suggestionViewport_.viewport(suggestionRows_ * suggestionRowHeight_);
      suggestionsPopup_.sizeRows(bounds, suggestionRows_ * suggestionRowHeight_);
      if (!suggestionRows_) suggestionsPopup_.setOpen(false);
    }
    auto view = content();
    if (!suggestions_.options.empty() && !password_) view.width = std::max(0.f, view.width - 18);
    layout_ = layout_.aligned(std::max(0.f, view.width - 1));
    hint_ = hint_.aligned(view.width);
    if (!std::exchange(reveal_, false) || !isFocused()) {
      return;
    }
    auto r = layout_.cursor(shownCaret());
    scroll_.x =
      std::clamp(std::min(r.x, std::max(scroll_.x, r.x + r.width - view.width)), 0.f, limit_.x);
    scroll_.y =
      std::clamp(std::min(r.y, std::max(scroll_.y, r.y + r.height - view.height)), 0.f, limit_.y);
  }

  void TextInput::paint(graphics::Canvas& canvas) const {
    paintFrame(canvas);
    auto view = content();
    auto s = style();
    canvas.save();
    if (!suggestions_.options.empty() && !password_) view.width = std::max(0.f, view.width - 18);
    canvas.clipRect(view);
    canvas.translate(Vec2{view.x, view.y} - scroll_);
    auto caret = shownCaret();
    bool composing = !editor_.preedit().empty();
    auto start =
      displayOffset(composing ? std::min(editor_.anchor(), editor_.caret()) : editor_.anchor());
    const auto selection=layout_.selection(start,caret);
    const auto* forced=detail::ForcedPaletteAccess::automatic(context_,s);
    using C=detail::SystemColor;
    for (auto r : selection) {
      if (composing) {
        r.y += r.height - 1;
        r.height = 1;
      }
      canvas.drawRect(r,{composing?s.foreground:forced?*forced->get(C::Highlight):
        s.widgetTheme?s.widgetTheme->selection:Color{135,181,255,140}});
    }
    canvas.drawText(hint_, {}, s.placeholder);
    canvas.drawText(layout_, {}, s.foreground);
    if(forced&&!composing) {
      // Text layout already accounts for grapheme boundaries, wrapping
      // and bidi visual fragments. Repaint only the selected glyph
      // fragments through those clips, rather than recoloring all text.
      for(const auto& r:selection) {
        canvas.save();
        canvas.clipRect(r);
        canvas.drawText(layout_,{},*forced->get(C::HighlightText));
        canvas.restore();
      }
    }
    if (isFocused() && caretVisible_) {
      canvas.drawRect(layout_.cursor(caret), {s.foreground});
    }
    canvas.restore();
    if (!suggestions_.options.empty() && !password_) {
      float x = bounds_.x + bounds_.width - 9, y = bounds_.y + bounds_.height / 2;
      for (int i = 0; i < 5; ++i)
        canvas.drawRect({x - 5 + i, y + (suggestionsOpen() ? 2 - i : i - 2), 10.f - 2 * i, 1}, {s.foreground});
    }
  }

  bool TextInput::onEvent(const Input& e) {
    using namespace detail;
    if (suggestionEvent(e)) return true;
    if (e.action == Action::Focus) {
      refresh();
      blink();
      return false;
    }
    if (e.action == Action::Blur) {
      timer_.reset();
      editor_.compose({});
      refresh();
      return false;
    }
    if (e.action == Action::Composition || e.action == Action::Text) {
      if (!editable()) {
        return false;
      }
      if (e.action == Action::Composition) {
        editor_.compose(e.text);
        refresh();
      } else if (!e.text.empty()) {
        insert(e.text);
      }
      return true;
    }
    auto anchor = editor_.anchor(), caret = editor_.caret();
    if (e.action == Action::Down || (e.action == Action::Move && hasPointerCapture())) {
      auto view = content();
      auto pos = logicalOffset(layout_.hitTest(e.position - Vec2{view.x, view.y} + scroll_));
      select(e.action == Action::Down && !e.modifiers.shift ? pos : anchor, pos);
      return true;
    }
    if (e.action != Action::KeyDown) {
      return false;
    }
    if (!editor_.preedit().empty()) {
      if (e.key == 27) {
        editor_.compose({});
        refresh();
      }
      return true;
    }
    bool command = e.modifiers.ctrl || e.modifiers.meta;
    bool shift = e.modifiers.shift;
    if (command) {
      switch (e.key) {
        case 'a':
          select(0, value().size());
          return true;
        case 'c':
        case 'x':
          if (!password_ && anchor != caret && context_ && context_->writeClipboard
            && context_->writeClipboard(std::string(editor_.selected())) && e.key == 'x') {
            insert({});
          }
          return true;
        case 'v':
          if (editable() && context_ && context_->readClipboard) {
            auto pasted = context_->readClipboard();
            if (!pasted.empty()) {
              insert(std::move(pasted));
            }
          }
          return true;
        case 'y':
        case 'z':
          if (editable()) {
            notify(e.key == 'y' || shift ? editor_.redo() : editor_.undo());
          }
          return true;
      }
    }
    auto move = [&](std::size_t to) {
      select(shift ? anchor : to, to);
    };
    switch (e.key) {
      case left:
      case right:
        if (!shift && anchor != caret) {
          move(e.key == left ? std::min(anchor, caret) : std::max(anchor, caret));
        } else if (command) {
          move(editor_.adjacent(e.key == right, true));
        } else {
          move(logicalOffset(layout_.visual(shownCaret(), e.key == right)));
        }
        return true;
      case up:
      case down:
      case home:
      case end:
        {
          if (!multiline_ || command) {
            move(e.key == up || e.key == home ? 0 : value().size());
            return true;
          }
          auto r = layout_.cursor(shownCaret());
          Vec2 p{r.x, r.y + r.height / 2};
          if (e.key == home) {
            p.x = -1;
          }
          if (e.key == end) {
            p.x = layout_.size.width + 1;
          }
          if (e.key == up) {
            p.y -= r.height;
          }
          if (e.key == down) {
            p.y += r.height;
          }
          move(logicalOffset(layout_.hitTest(p)));
          return true;
        }
      case 8:
      case 127:
        if (editable()) {
          if (anchor == caret) {
            editor_.select(caret, editor_.adjacent(e.key == 127, command));
          }
          insert({});
        }
        return true;
      case 9:
        if (!tab_ || shift) {
          return false;
        }
        insert("\t");
        return true;
      case 13:
        if (enter_ && !command) {
          insert("\n");
        } else {
          if(editable())setValidationInteracted(true);
          auto alive = lifetime();
          if (validInputValue(kind_, value(), required_)) events.publish(Submitted{value()});
          if (!alive.expired()) detail::submitContainingForm(*this);
        }
        return true;
      default:
        return false;
    }
  }
}  // namespace ladybyte::ui
