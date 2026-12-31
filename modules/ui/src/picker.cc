#include <ladybyte/ui/color_picker.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/date_picker.h>

#include <algorithm>
#include <format>

#include "control_keys.h"
#include "forced_palette_access.h"
#include "layout.h"

namespace ladybyte::ui {
  namespace detail {
    Picker::Picker(Type type, int columns, int rows)
      : Element(type),
        columns_(columns),
        rows_(rows) {
      popup_.draw = [this](graphics::Canvas& c) {
        auto r = popup_.bounds();
        c.save();
        c.clipRect(r);
        const auto& theme = context_->theme();
        const auto* forced=ForcedPaletteAccess::automatic(context_,style());
        c.drawRect(r, {forced?*forced->get(SystemColor::Field):theme.palette ? theme.palette->surfaceContainer : theme.button.background});
        drawGrid(c);
        if(forced)c.drawRect(r,{*forced->get(SystemColor::ButtonBorder),1,graphics::PaintStyle::Stroke});
        c.restore();
      };
    }

    void Picker::arrange(Rect r) {
      if (!parent_) {
        auto s = style();
        r.height =
          std::min(r.height, s.height.value_or(extent_.height + s.padding.top + s.padding.bottom));
      }
      Element::arrange(r);
      if (!context_) {
        return;
      }
      float room = std::max(r.y, context_->viewport().height - r.y - r.height);
      height_ = std::min(rows_ * 28.f, room);
      if (height_ < rows_ * 18.f || r.width < columns_ * 18.f) {
        height_ = 0;
        popup_.setOpen(false);
      }
      popup_.sizeRows(r, height_);
    }

    Rect Picker::cell(int index) const {
      auto r = popup_.bounds();
      float w = r.width / columns_, h = r.height / rows_;
      return {r.x + index % columns_ * w, r.y + index / columns_ * h, w, h};
    }

    void Picker::mark(graphics::Canvas& c, int index) const {
      const auto* forced=ForcedPaletteAccess::automatic(context_,style());
      c.drawRect(cell(index), {forced?*forced->get(SystemColor::Highlight):context_->theme().pressed});
    }

    bool Picker::onEvent(const Input& e) {
      if (e.action == Action::Blur || e.action == Action::Cancel) {
        popup_.setOpen(false);
        return false;
      }
      if (e.action == Action::KeyDown) {
        if (e.key == 27 && isOpen()) {
          popup_.setOpen(false);
          return true;
        }
        if (e.key == 13 || e.key == 32) {
          if (e.repeat) {
            return true;
          }
          if (isOpen()) {
            accept();
          } else if (height_) {
            resetPreview();
            popup_.setOpen(true);
          }
          return true;
        }
        return isOpen() && navigate(e.key);
      }
      if (e.action == Action::Up) {
        auto r = popup_.bounds();
        if (isOpen() && r.contains(e.position) && r.width > 0 && r.height > 0) {
          int x = std::min(columns_ - 1, int((e.position.x - r.x) * columns_ / r.width));
          int y = std::min(rows_ - 1, int((e.position.y - r.y) * rows_ / r.height));
          pick(y * columns_ + x);
          return true;
        }
        if (state().hovered && bounds_.contains(e.position)) {
          resetPreview();
          popup_.setOpen(!isOpen() && height_ > 0);
          return true;
        }
      }
      return e.action == Action::Down;
    }

    void Picker::paint(graphics::Canvas& c) const {
      paintFrame(c);
      auto r = content();
      c.save();
      c.clipRect(r);
      float x = r.x + r.width - 6, y = r.y + r.height / 2;
      for (int i = 0; i < 5; ++i) {
        c.drawRect({x - 5 + i, y + (isOpen() ? 2 - i : i - 2), 10.f - 2 * i, 1},
          {style().foreground});
      }
      r.width = inner(r.width, 16);
      c.clipRect(r);
      drawValue(c, r);
      c.restore();
    }
  }  // namespace detail

  namespace {
    constexpr Color palette[] = {{0, 0, 0},
      {96, 96, 96},
      {192, 192, 192},
      {255, 255, 255},
      {255, 0, 0},
      {255, 128, 0},
      {255, 255, 0},
      {128, 255, 0},
      {0, 255, 0},
      {0, 160, 128},
      {0, 255, 255},
      {0, 128, 255},
      {0, 0, 255},
      {128, 0, 255},
      {255, 0, 255},
      {255, 0, 128}};

    void swatch(graphics::Canvas& c, Rect r, Color color, Color border) {
      c.drawRect(r, {border});
      c.drawRect({r.x + 1, r.y + 1, detail::inner(r.width, 2), detail::inner(r.height, 2)},
        {color});
    }
  }  // namespace

  ColorPicker::ColorPicker(Color value)
    : Picker(Type::ColorPicker, 4, 4),
      value_(value) {
  }

  void ColorPicker::setValue(Color value) {
    value_ = value;
    resetPreview();
    invalidatePaint();
  }

  void ColorPicker::resetPreview() {
    auto it = std::ranges::find(palette, value_);
    cursor_ = it == std::end(palette) ? 0 : int(it - palette);
  }

  void ColorPicker::commit() {
    auto color = palette[cursor_];
    if (color != value_) {
      setValue(color);
      events.publish(ColorChanged(color));
    }
  }

  void ColorPicker::pick(int index) {
    cursor_ = index;
    accept();
  }

  bool ColorPicker::navigate(std::uint32_t key) {
    switch (key) {
      case detail::left:
        cursor_ = std::max(0, cursor_ - 1);
        break;
      case detail::right:
        cursor_ = std::min(15, cursor_ + 1);
        break;
      case detail::up:
        if (cursor_ >= 4) {
          cursor_ -= 4;
        }
        break;
      case detail::down:
        if (cursor_ < 12) {
          cursor_ += 4;
        }
        break;
      case detail::home:
        cursor_ = 0;
        break;
      case detail::end:
        cursor_ = 15;
        break;
      default:
        return false;
    }
    invalidatePaint();
    return true;
  }

  Size ColorPicker::measureContent(Size, text::TextLayoutEngine&) {
    return {112, 20};
  }

  void ColorPicker::drawValue(graphics::Canvas& c, Rect r) const {
    swatch(c, r, value_, style().border);
  }

  void ColorPicker::drawGrid(graphics::Canvas& c) const {
    mark(c, cursor_);
    for (int i = 0; i < 16; ++i) {
      auto r = cell(i);
      swatch(c,
        {r.x + 3, r.y + 3, detail::inner(r.width, 6), detail::inner(r.height, 6)},
        palette[i],
        style().border);
    }
  }

  using namespace std::chrono;

  DatePicker::DatePicker(Date date)
    : Picker(Type::DatePicker, 7, 8) {
    setValue(date);
  }

  void DatePicker::setValue(Date date) {
    if (!detail::validDate(date)) {
      throw std::invalid_argument("Invalid calendar date");
    }
    value_ = cursor_ = date;
    invalidateLayout();
  }

  void DatePicker::resetPreview() {
    cursor_ = value_;
    invalidateLayout();
  }

  void DatePicker::commit() {
    if (cursor_ != value_) {
      setValue(cursor_);
      events.publish(DateChanged(value_));
    }
  }

  void DatePicker::shiftMonth(int delta) {
    auto target = cursor_.year() / cursor_.month() + months{delta};
    if (target.year() < year{1} || target.year() > year{9999}) {
      return;
    }
    cursor_ = target / std::min(cursor_.day(), (target / last).day());
    invalidateLayout();
  }

  bool DatePicker::navigate(std::uint32_t key) {
    int delta;
    switch (key) {
      case detail::left:
        delta = -1;
        break;
      case detail::right:
        delta = 1;
        break;
      case detail::up:
        delta = -7;
        break;
      case detail::down:
        delta = 7;
        break;
      case detail::home:
        delta = 1 - int(unsigned(cursor_.day()));
        break;
      case detail::end:
        delta = int(unsigned((cursor_.year() / cursor_.month() / last).day()))
          - int(unsigned(cursor_.day()));
        break;
      case detail::pageUp:
        shiftMonth(-1);
        return true;
      case detail::pageDown:
        shiftMonth(1);
        return true;
      default:
        return false;
    }
    Date next{sys_days{cursor_} + days{delta}};
    if (next.year() >= year{1} && next.year() <= year{9999}) {
      cursor_ = next;
      invalidateLayout();
    }
    return true;
  }

  int DatePicker::firstCell() const {
    auto first = cursor_.year() / cursor_.month() / 1;
    return 14 + weekday{sys_days{first}}.iso_encoding() - 1;
  }

  void DatePicker::pick(int index) {
    if (index == 0 || index == 6) {
      shiftMonth(index == 0 ? -1 : 1);
      return;
    }
    int number = index - firstCell() + 1;
    if (number < 1 || number > 31) {
      return;
    }
    auto date = cursor_.year() / cursor_.month() / number;
    if (!date.ok()) {
      return;
    }
    cursor_ = date;
    accept();
  }

  Size DatePicker::measureContent(Size, text::TextLayoutEngine& engine) {
    auto font = style().font;
    layout_ = engine.layout(std::format("{:%F}", value_), font);
    title_ = engine.layout(std::format("{:%Y-%m}", cursor_), font);
    previous_ = engine.layout("<", font);
    next_ = engine.layout(">", font);
    for (int i = 0; i < 7; ++i) {
      weekdays_[i] = engine.layout(std::string(1, "MTWTFSS"[i]), font);
    }
    for (int i = 0; i < 31; ++i) {
      days_[i] = engine.layout(std::to_string(i + 1), font);
    }
    return {std::max(196.f, layout_.size.width + 16), std::max(20.f, layout_.size.height)};
  }

  void DatePicker::drawValue(graphics::Canvas& c, Rect r) const {
    c.drawText(layout_, {r.x, r.y + (r.height - layout_.size.height) / 2}, style().foreground);
  }

  void DatePicker::drawGrid(graphics::Canvas& c) const {
    const auto resolved=style();
    const auto* forced=detail::ForcedPaletteAccess::automatic(context_,resolved);
    using C=detail::SystemColor;
    const int selected=firstCell()+int(unsigned(cursor_.day()))-1;
    auto draw = [&](int index, const text::TextLayout& label) {
      auto color=forced?*forced->get(index==selected?C::HighlightText:C::FieldText):resolved.foreground;
      auto r = cell(index);
      c.drawText(label,
        {r.x + (r.width - label.size.width) / 2, r.y + (r.height - label.size.height) / 2},
        color);
    };
    draw(0, previous_);
    draw(3, title_);
    draw(6, next_);
    for (int i = 0; i < 7; ++i) {
      draw(7 + i, weekdays_[i]);
    }
    int start = firstCell();
    mark(c, start + int(unsigned(cursor_.day())) - 1);
    int count = int(unsigned((cursor_.year() / cursor_.month() / last).day()));
    for (int i = 0; i < count; ++i) {
      draw(start + i, days_[i]);
    }
  }
}  // namespace ladybyte::ui
