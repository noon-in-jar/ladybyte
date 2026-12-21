#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/context.h>

#include <algorithm>
#include <limits>

#include "control_keys.h"
#include "layout.h"

namespace ladybyte::ui {
  void ComboBox::setItems(std::vector<std::string> items) {
    if (items.size() > std::numeric_limits<int>::max()) {
      throw std::length_error("Too many combo box items");
    }
    items_ = std::move(items);
    if (selected_ >= static_cast<int>(items_.size())) {
      selected_ = -1;
    }
    floating_.setOpen(false);
    first_ = 0;
    labels_.clear();
    invalidateLayout();
  }

  void ComboBox::setSelectedIndex(int index) {
    if (index < -1 || index >= static_cast<int>(items_.size())) {
      throw std::out_of_range("Invalid combo box index");
    }
    selected_ = index;
    highlight(std::max(index, 0));
  }

  void ComboBox::highlight(int index) {
    highlight_ = index;
    if (rows_) {
      first_ = std::clamp(first_, index - rows_ + 1, index);
    }
    invalidatePaint();
  }

  void ComboBox::choose(int index) {
    floating_.dismiss(DismissReason::Selection);
    bool changed = index != selected_;
    setSelectedIndex(index);
    if (changed) {
      events.publish(SelectionChanged(index));
    }
  }

  Size ComboBox::measureContent(Size, text::TextLayoutEngine& engine) {
    auto font = style().font;
    labels_.clear();
    Size size{96, 18};
    for (auto& item : items_) {
      auto& label = labels_.emplace_back(engine.layout(item, font));
      size.width = std::max(size.width, label.size.width + 24);
      size.height = std::max(size.height, label.size.height);
    }
    rowHeight_ = size.height + 8;
    return size;
  }

  void ComboBox::arrange(Rect r) {
    // A standalone root gets the viewport. Leave space for its popup.
    // Inside a panel the parent has already resolved CSS and box limits.
    if (!parent_) {
      auto s = style();
      auto height = s.height.value_or(rowHeight_ - 8 + s.padding.top + s.padding.bottom);
      r.height = std::min(r.height, height);
    }
    Element::arrange(r);
    if (!context_ || rowHeight_ <= 0) {
      return;
    }
    auto view = context_->viewport();
    float below = std::max(0.f, view.height - r.y - r.height);
    float above = std::max(0.f, r.y);
    int count = static_cast<int>(items_.size());
    int limit = std::min(8, count);
    rows_ = static_cast<int>(std::min(float(limit), std::max(above, below) / rowHeight_));
    floating_.sizeRows(r, rows_ * rowHeight_);
    if (!rows_) {
      floating_.setOpen(false);
    } else {
      highlight_ = std::clamp(highlight_, 0, count - 1);
      first_ = std::min(count - rows_, std::clamp(first_, highlight_ - rows_ + 1, highlight_));
    }
  }

  bool ComboBox::onEvent(const Input& e) {
    if (e.action == Action::Blur || e.action == Action::Cancel) {
      floating_.setOpen(false);
      invalidatePaint();
      return false;
    }
    if (items_.empty()) {
      return false;
    }
    if (e.action == Action::KeyDown) {
      if (e.key == 27 && isOpen()) {
        floating_.setOpen(false);
        invalidatePaint();
        return true;
      }
      if (e.key == 13 || e.key == 32) {
        if (e.repeat) {
          return true;
        }
        if (isOpen()) {
          choose(highlight_);
        } else if (rows_) {
          floating_.setOpen(true);
          highlight(std::max(selected_, 0));
        }
        return true;
      }
      int index = isOpen() ? highlight_ : selected_;
      int last = static_cast<int>(items_.size()) - 1;
      if (e.key == detail::home) {
        index = 0;
      } else if (e.key == detail::end) {
        index = last;
      } else if (e.key == detail::up) {
        index = std::max(0, index - 1);
      } else if (e.key == detail::down) {
        index = std::min(last, index + 1);
      } else {
        return false;
      }
      if (isOpen()) {
        highlight(index);
      } else {
        choose(index);
      }
      return true;
    }
    if (isOpen() && e.action == Action::Wheel && e.delta.y != 0) {
      int last = static_cast<int>(items_.size()) - 1;
      highlight(std::clamp(highlight_ + (e.delta.y > 0 ? 1 : -1), 0, last));
      return true;
    }
    auto popup = floating_.bounds();
    if (isOpen() && popup.contains(e.position)) {
      int row = std::min(rows_ - 1, int((e.position.y - popup.y) / rowHeight_));
      if (e.action == Action::Move) {
        highlight(first_ + row);
      }
      if (e.action == Action::Up) {
        choose(first_ + row);
      }
      return true;
    }
    if (e.action == Action::Up && state().hovered && bounds_.contains(e.position)) {
      floating_.setOpen(!isOpen() && rows_ > 0);
      highlight(std::max(selected_, 0));
      return true;
    }
    return e.action == Action::Down;
  }

  void ComboBox::paint(graphics::Canvas& c) const {
    paintFrame(c);
    auto r = content();
    auto color = style().foreground;
    c.save();
    c.clipRect(r);
    float x = r.x + r.width - 6, y = r.y + r.height / 2;
    for (int i = 0; i < 5; ++i) {
      c.drawRect({x - 5 + i, y + (isOpen() ? 2 - i : i - 2), 10.f - 2 * i, 1}, {color});
    }
    if (selected_ >= 0 && selected_ < static_cast<int>(labels_.size())) {
      auto& label = labels_[selected_];
      c.clipRect({r.x, r.y, detail::inner(r.width, 16), r.height});
      c.drawText(label, {r.x, y - label.size.height / 2}, color);
    }
    c.restore();
  }

  void ComboBox::paintPopup(graphics::Canvas& c) const {
    if (!isOpen()) {
      return;
    }
    auto& theme = context_->theme();
    auto s = style();
    c.save();
    auto popup = floating_.bounds();
    c.clipRect(popup);
    c.drawRect(popup, {theme.button.background});
    for (int i = 0; i < rows_; ++i) {
      int index = first_ + i;
      auto& label = labels_[index];
      float y = popup.y + i * rowHeight_;
      if (index == highlight_) {
        c.drawRect({popup.x, y, popup.width, rowHeight_}, {theme.pressed});
      }
      c.drawText(label, {popup.x + 8, y + (rowHeight_ - label.size.height) / 2}, s.foreground);
    }
    c.restore();
  }
}  // namespace ladybyte::ui
