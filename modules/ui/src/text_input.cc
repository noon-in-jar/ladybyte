#include <ladybyte/ui/form.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/text_input.h>

#include <algorithm>
#include <cmath>

#include "control_keys.h"

namespace ladybyte::ui {
  void TextInput::setValue(std::string value) {
    normalizeSingleLine(value);
    if (value != editor_.value()) {
      validateAssignedValue(value);
      editor_.reset(std::move(value));
      refresh();
    }
  }

  void TextInput::setReadOnly(bool value) {
    readOnly_ = value;
    if (value) {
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

  void TextInput::notify(bool changed) {
    refresh();
    if (changed) {
      events.publish(TextChanged{value()});
    }
  }

  void TextInput::insert(std::string text) {
    if (!editable()) {
      return;
    }
    normalizeSingleLine(text);
    editor_.compose({});
    notify(editor_.replace(text, limitLength_, validate_));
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
    scrolling_ = true;
    scrollingX_.reset();
    scrollingY_.reset();
    return {std::max(layout_.size.width + 1, hint_.size.width),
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
    auto view = content();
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
    canvas.clipRect(view);
    canvas.translate(Vec2{view.x, view.y} - scroll_);
    auto caret = shownCaret();
    bool composing = !editor_.preedit().empty();
    auto start =
      displayOffset(composing ? std::min(editor_.anchor(), editor_.caret()) : editor_.anchor());
    for (auto r : layout_.selection(start, caret)) {
      if (composing) {
        r.y += r.height - 1;
        r.height = 1;
      }
      canvas.drawRect(r, {composing ? s.foreground : s.widgetTheme
        ? s.widgetTheme->selection : Color{135, 181, 255, 140}});
    }
    canvas.drawText(hint_, {}, s.placeholder);
    canvas.drawText(layout_, {}, s.foreground);
    if (isFocused() && caretVisible_) {
      canvas.drawRect(layout_.cursor(caret), {s.foreground});
    }
    canvas.restore();
  }

  bool TextInput::onEvent(const Input& e) {
    using namespace detail;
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
          auto alive = lifetime();
          if (checkValidity()) events.publish(Submitted{value()});
          if (!alive.expired()) detail::submitContainingForm(*this);
        }
        return true;
      default:
        return false;
    }
  }
}  // namespace ladybyte::ui
