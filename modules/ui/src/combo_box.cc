#include "forced_palette_access.h"
#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/context.h>

#include <algorithm>
#include <limits>

#include "control_keys.h"
#include "layout.h"

namespace ladybyte::ui {
  void ComboBox::optionsChanging(const Choices&, int) {
    floating_.setOpen(false);
    viewport_.scrollTo(0);
    text_.invalidate();
    labels_.clear();
    selected_.reset();
    selectedLayout_ = -1;
    invalidateLayout();
  }

  void ComboBox::selectionChanging(int index) {
    highlight(choiceRows().initial(index));
  }

  void ComboBox::highlight(int index) {
    highlight_ = index;
    if (rows_ && index >= 0) viewport_.reveal(static_cast<std::size_t>(choiceRows().rowFor(index)));
    invalidatePaint();
  }

  void ComboBox::choose(int index) {
    if (!choiceRows().selectable(index)) return;
    floating_.dismiss(DismissReason::Selection);
    if (acceptUserIndex(index)) {
      events.publish(SelectionChanged(index));
    }
  }

  Size ComboBox::measureContent(Size, text::TextLayoutEngine& engine) {
    auto font = style().font;
    if (!text_.matches(engine, font)) {
      Size measured{96, 18};
      for (int i = 0; i < choiceRows().rowCount(); ++i) {
        auto label = engine.layout(choiceRows().row(i).label, font);
        measured.width = std::max(measured.width, label.size.width + 24);
        measured.height = std::max(measured.height, label.size.height);
      }
      text_.reset(engine, font);
      labels_.clear();
      selected_.reset();
      selectedLayout_ = -1;
      measured_ = measured;
      rowHeight_ = measured_.height + 8;
      viewport_.fixed(choiceRows().rowCount(), rowHeight_);
    }
    return measured_;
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
    int count = choiceRows().rowCount();
    int limit = std::min(8, count);
    rows_ = static_cast<int>(std::min(float(limit), std::max(above, below) / rowHeight_));
    viewport_.viewport(double(rows_) * rowHeight_);
    floating_.sizeRows(r, rows_ * rowHeight_);
    if (!rows_) {
      floating_.setOpen(false);
    } else {
      highlight_ = choiceRows().initial(highlight_);
      if (highlight_ >= 0) viewport_.reveal(static_cast<std::size_t>(choiceRows().rowFor(highlight_)));
    }
  }

  bool ComboBox::onEvent(const Input& e) {
    if (e.action == Action::Blur || e.action == Action::Cancel) {
      floating_.setOpen(false);
      invalidatePaint();
      return false;
    }
    if (choiceRows().rowCount() == 0) {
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
          highlight(choiceRows().initial(selectedIndex()));
        }
        return true;
      }
      int index = isOpen() ? highlight_ : selectedIndex();
      if (e.key == detail::home) {
        index = choiceRows().first();
      } else if (e.key == detail::end) {
        index = choiceRows().last();
      } else if (e.key == detail::up) {
        index = choiceRows().advance(index < 0 ? choiceRows().count() : index, -1);
      } else if (e.key == detail::down) {
        index = choiceRows().advance(index, 1);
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
      viewport_.scrollTo(viewport_.offset() + (e.delta.y > 0 ? 1 : -1) * rowHeight_);
      invalidatePaint();
      return true;
    }
    auto popup = floating_.bounds();
    if (isOpen() && popup.contains(e.position)) {
      auto index = viewport_.at(viewport_.offset() + e.position.y - popup.y);
      if (index >= static_cast<std::size_t>(choiceRows().rowCount())) return true;
      const auto& row = choiceRows().row(static_cast<int>(index));
      if (row.disabled) return true;
      if (e.action == Action::Move) {
        highlight(row.index);
      }
      if (e.action == Action::Up) {
        choose(row.index);
      }
      return true;
    }
    if (e.action == Action::Up && state().hovered && bounds_.contains(e.position)) {
      floating_.setOpen(!isOpen() && rows_ > 0);
      highlight(choiceRows().initial(selectedIndex()));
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
    if (text_ && selectedIndex() >= 0 && selectedIndex() < static_cast<int>(items().size())) {
      if (!selected_ || selectedLayout_ != selectedIndex()) {
        selected_ = text_.shape(items()[selectedIndex()]);
        selectedLayout_ = selectedIndex();
      }
      auto& label = *selected_;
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
    const auto* forced=detail::ForcedPaletteAccess::automatic(context_,s);
    using C=detail::SystemColor;
    c.save();
    auto popup = floating_.bounds();
    c.clipRect(popup);
    c.drawRect(popup,{forced?*forced->get(C::Field):
      theme.palette?theme.palette->surfaceContainer:theme.button.background});
    auto range = viewport_.visible();
    labels_.retain(range);
    for (auto index = range.first; index < range.end; ++index) {
      auto& label = labels_.get(index, [&](auto i) { return text_.shape(choiceRows().row(static_cast<int>(i)).label); });
      float y = popup.y + float(viewport_.start(index) - viewport_.offset());
      const auto& row = choiceRows().row(static_cast<int>(index));
      const bool highlighted=row.index>=0&&row.index==highlight_&&(!forced||!row.disabled);
      if(highlighted)c.drawRect({popup.x,y,popup.width,rowHeight_},
        {forced?*forced->get(C::Highlight):theme.pressed});
      auto color=s.foreground;
      if(forced)color=*forced->get(row.disabled?C::GrayText:highlighted?C::HighlightText:C::FieldText);
      else if(row.disabled)color.alpha/=2;
      c.drawText(label, {popup.x + (row.grouped ? 20.f : 8.f), y + (rowHeight_ - label.size.height) / 2}, color);
    }
    c.restore();
  }
}  // namespace ladybyte::ui
