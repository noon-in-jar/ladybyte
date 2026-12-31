#include "forced_palette_access.h"
#include <ladybyte/ui/detail/numeric_range.h>
#include <ladybyte/ui/panel.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/progress_bar.h>
#include <ladybyte/ui/radio_button.h>
#include <ladybyte/ui/separator.h>
#include <ladybyte/ui/slider.h>
#include <ladybyte/ui/spin_box.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <stdexcept>

#include "control_keys.h"
#include "layout.h"

namespace ladybyte::ui {
  Toggle::Toggle(Type type, std::string text, bool checked)
    : Element(type),
      detail::ToggleModel(checked) {
    setText(std::move(text));
  }

  void RadioButton::attach(Context* c) {
    Element::attach(c);
    if (checked()) {
      excludePeers();
    }
  }

  void RadioButton::groupChanged() {
    invalidateLayout();
    if (checked()) {
      excludePeers();
    }
  }

  void RadioButton::excludePeers() {
    if (auto* panel = dynamic_cast<Panel*>(parent_)) {
      for (auto& child : panel->children_) {
        auto* peer = dynamic_cast<RadioButton*>(child.get());
        excludePeer(*this, peer);
      }
    }
  }

  bool Toggle::onEvent(const Input& e) {
    if (e.action == Action::KeyDown && e.key != 13 && e.key != 32) {
      return false;
    }
    if ((e.action == Action::Up && state().hovered) || (e.action == Action::KeyDown && !e.repeat)) {
      if (activate(type_ == Type::RadioButton))
        events.publish(CheckedChanged(checked()));
    }
    return e.action == Action::Down || e.action == Action::Up || e.action == Action::KeyDown;
  }

  Size Toggle::measureContent(Size max, text::TextLayoutEngine& engine) {
    float width = type_ == Type::Switch ? 34 : 18;
    if (!text().empty()) {
      width += 8;
    }
    auto size = Element::measureContent({detail::inner(max.width, width), max.height}, engine);
    return {width + size.width, std::max(18.f, size.height)};
  }

  void Toggle::paint(graphics::Canvas& c) const {
    paintFrame(c);
    auto s = style();
    auto r = content();
    auto x = r.x, y = r.y + (r.height - 18) / 2;
    c.save();
    c.clipRect(r);
    bool radio = type_ == Type::RadioButton;
    bool toggle = type_ == Type::Switch;
    const bool indeterminate=type_==Type::CheckBox&&mixed();
    if (s.widgetTheme) {
      const auto& a = *s.widgetTheme;
      if (toggle) {
        const auto track = checked() ? a.indicator : a.inactiveTrack;
        c.drawRoundedRect({x, y, 34, 18}, 9, {track});
        if (!checked())
          c.drawRoundedRect({x, y, 34, 18}, 9, {a.indicator, 1, graphics::PaintStyle::Stroke});
        c.drawRoundedRect({x + (checked() ? 18 : 2), y + 2, 14, 14}, 7,
          {checked() ? a.onIndicator : a.indicator});
      } else {
        const Rect icon{x + 1, y + 1, 16, 16};
        if (!radio && (checked()||indeterminate)) c.drawRoundedRect(icon, 3, {a.indicator});
        else c.drawRoundedRect(icon, radio ? 8 : 3, {a.indicator, 2, graphics::PaintStyle::Stroke});
        if (indeterminate) c.drawRoundedRect({x+4,y+8,10,2},1,{a.onIndicator});
        else if (checked()) {
          if (radio) c.drawRoundedRect({x + 4, y + 4, 10, 10}, 5, {a.indicator});
          else {
            c.save();
            c.transform({.position = {x + 8, y + 12}, .rotation = -std::numbers::pi_v<float> / 4});
            c.drawRoundedRect({-1, -6, 2, 7}, 1, {a.onIndicator});
            c.drawRoundedRect({-1, -1, 10, 2}, 1, {a.onIndicator});
            c.restore();
          }
        }
      }
    } else if (auto palette=detail::ForcedPaletteAccess::automatic(context_,s)) {
      using C=detail::SystemColor;
      const bool disabled=state().disabled;
      const auto base=*palette->get(C::ButtonFace);
      const auto ink=*palette->get(disabled?C::GrayText:C::ButtonText);
      const auto active=*palette->get(disabled?C::GrayText:C::Highlight);
      const auto onActive=*palette->get(disabled?C::ButtonFace:C::HighlightText);
      if(toggle) {
        c.drawRoundedRect({x,y,34,18},9,{checked()?active:base});
        c.drawRoundedRect({x,y,34,18},9,{checked()?active:ink,1,graphics::PaintStyle::Stroke});
        c.drawRoundedRect({x+(checked()?18:2),y+2,14,14},7,{checked()?onActive:ink});
      } else {
        const Rect icon{x+1,y+1,16,16};
        if(!radio&&(checked()||indeterminate))c.drawRoundedRect(icon,3,{active});
        else c.drawRoundedRect(icon,radio?8:3,{ink,2,graphics::PaintStyle::Stroke});
        if(indeterminate)c.drawRoundedRect({x+4,y+8,10,2},1,{onActive});
        else if(checked()) {
          if(radio)c.drawRoundedRect({x+4,y+4,10,10},5,{active});
          else {
            c.save();c.transform({.position={x+8,y+12},.rotation=-std::numbers::pi_v<float>/4});
            c.drawRoundedRect({-1,-6,2,7},1,{onActive});
            c.drawRoundedRect({-1,-1,10,2},1,{onActive});c.restore();
          }
        }
      }
    } else if (toggle) {
      c.drawRoundedRect({x, y, 34, 18}, 9, {checked() ? s.foreground : s.border});
      c.drawRoundedRect({x + (checked() ? 18 : 2), y + 2, 14, 14}, 7, {s.background});
    } else {
      c.drawRoundedRect({x + 1, y + 1, 16, 16},
        radio ? 8 : 3,
        {s.foreground, 2, graphics::PaintStyle::Stroke});
      if (indeterminate) c.drawRoundedRect({x+4,y+8,10,2},1,{s.foreground});
      else if (checked()) {
        if (radio) {
          c.drawRoundedRect({x + 4, y + 4, 10, 10}, 5, {s.foreground});
        } else {
          c.save();
          c.transform({.position = {x + 8, y + 12}, .rotation = -std::numbers::pi_v<float> / 4});
          c.drawRoundedRect({-1, -6, 2, 7}, 1, {s.foreground});
          c.drawRoundedRect({-1, -1, 10, 2}, 1, {s.foreground});
          c.restore();
        }
      }
    }
    if (!text().empty()) {
      c.drawText(layout_,
        {x + (toggle ? 42 : 26), r.y + (r.height - layout_.size.height) / 2},
        s.foreground);
    }
    c.restore();
  }

  void RangeControl::rangeChanged(bool changed) {
    if (changed) valueChanged();
    // A changed bound can change the range selector even when the
    // committed value did not move (an active SpinBox draft may be outside).
    if (type_ == Type::SpinBox) invalidateLayout();
    else invalidatePaint();
  }

  void RangeControl::valueChanged() {
    if (auto* spin=dynamic_cast<SpinBox*>(this)) {
      spin->cancelEdit();
      invalidateLayout();
    } else invalidatePaint();
  }

  void RangeControl::change(double next) {
    if (acceptUserValue(std::clamp(next, range().minimum, range().maximum))) {
      events.publish(ValueChanged(value()));
    }
  }

  bool RangeControl::adjust(const Input& e) {
    if (e.action != Action::KeyDown) {
      return false;
    }
    switch (e.key) {
      case detail::home:
        change(range().minimum);
        break;
      case detail::end:
        change(range().maximum);
        break;
      case detail::left:
      case detail::down:
        change(value() - range().step);
        break;
      case detail::right:
      case detail::up:
        change(value() + range().step);
        break;
      default:
        return false;
    }
    return true;
  }

  void RangeControl::paintTrack(graphics::Canvas& c, bool thumb) const {
    paintFrame(c);
    auto r = content();
    auto s = style();
    float radius = thumb ? std::min({8.f, r.width / 2, r.height / 2}) : 0;
    float h = std::min(s.widgetTheme ? 4.f : (thumb ? 4.f : 10.f), r.height);
    auto width = r.width - 2 * radius;
    float x = r.x + radius, y = r.y + (r.height - h) / 2;
    auto track=s.border,active=s.foreground;
    if(auto palette=detail::ForcedPaletteAccess::automatic(context_,s)) {
      using C=detail::SystemColor;
      track=*palette->get(C::ButtonBorder);
      active=*palette->get(state().disabled?C::GrayText:C::Highlight);
    }
    c.drawRoundedRect({x, y, width, h}, h / 2, {track});
    float fill = width * fraction();
    if (fill > 0) {
      c.drawRoundedRect({x, y, fill, h}, h / 2, {active});
    }
    if (thumb) {
      c.drawRoundedRect({x + fill - radius, r.y + r.height / 2 - radius, 2 * radius, 2 * radius},
        radius,
        {active});
    }
  }

  void ProgressBar::setIndeterminate(bool value) {
    if(indeterminate_==value)return;
    indeterminate_=value;
    invalidateAttributeChange();
  }

  void ProgressBar::paint(graphics::Canvas& canvas) const {
    if(!indeterminate_) { paintTrack(canvas,false);return; }
    paintFrame(canvas);
    const auto r=content();
    if(r.empty())return;
    const auto s=style();
    const float h=std::min(s.widgetTheme?4.f:10.f,r.height);
    const float y=r.y+(r.height-h)/2;
    auto track=s.border,active=s.foreground;
    if(auto palette=detail::ForcedPaletteAccess::automatic(context_,s)) {
      using C=detail::SystemColor;
      track=*palette->get(C::ButtonBorder);
      active=*palette->get(state().disabled?C::GrayText:C::Highlight);
    }
    canvas.drawRoundedRect({r.x,y,r.width,h},h/2,{track});
    // A travelling segment denotes activity, not a completion fraction.
    // Use the existing host clock; detached/hidden bars do not renew frames.
    float phase=0;
    if(context_) {
      const auto now=context_->frameTime_;
      const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
      phase=float(ms%1600)/800.f;
      if(phase>1)phase=2-phase;
      context_->progressFrame_=std::min(context_->progressFrame_,now+std::chrono::milliseconds(32));
    }
    const float segment=r.width/3;
    canvas.drawRoundedRect({r.x+(r.width-segment)*phase,y,segment,h},h/2,{active});
  }

  bool Slider::onEvent(const Input& e) {
    if (e.action == Action::Down || e.action == Action::Up
      || (e.action == Action::Move && state().pressed)) {
      auto r = content();
      float radius = std::min({8.f, r.width / 2, r.height / 2});
      if (r.width > 2 * radius) {
        double t = std::clamp((e.position.x - r.x - radius) / (r.width - 2 * radius), 0.f, 1.f);
        change(std::lerp(range().minimum, range().maximum, t));
      }
      return true;
    }
    return adjust(e);
  }

  RangeConstraintState SpinBox::rangeConstraintState() const {
    return detail::classifyRange(range(),draft_.empty()
      ? std::optional<double>{value()} : draftValue_);
  }

  Size SpinBox::measureContent(Size, text::TextLayoutEngine& engine) {
    layout_ =
      engine.layout(draft_.empty() ? std::format("{:.12g}", value()) : draft_, style().font);
    return {std::max(100.f, layout_.size.width + 52), std::max(20.f, layout_.size.height)};
  }

  int SpinBox::direction(Vec2 point) const {
    auto r = content();
    auto edge = std::min(24.f, r.width / 2);
    if (point.x < r.x + edge) {
      return -1;
    }
    if (point.x >= r.x + r.width - edge) {
      return 1;
    }
    return 0;
  }

  void SpinBox::cancelEdit() {
    if (!draft_.empty()) {
      draft_.clear();
      draftValue_.reset();
      invalidateLayout();
    }
  }

  bool SpinBox::onEvent(const Input& e) {
    if (e.action == Action::Down) {
      cancelEdit();
      pressed_ = direction(e.position);
      return true;
    }
    if (e.action == Action::Up) {
      int step = std::exchange(pressed_, 0);
      if (step && state().hovered && step == direction(e.position)) {
        change(value() + step * range().step);
      }
      return true;
    }
    if (e.action == Action::Cancel || e.action == Action::Blur) {
      pressed_ = 0;
      cancelEdit();
      return false;
    }
    if (e.action != Action::KeyDown || e.modifiers.ctrl || e.modifiers.alt || e.modifiers.meta) {
      return false;
    }
    if ((e.key >= '0' && e.key <= '9') || (e.key == '-' && draft_.empty())
      || (e.key == '.' && !draft_.contains('.'))) {
      draft_ += static_cast<char>(e.key);
      draftValue_=detail::parseSpinDecimal(draft_);
      invalidateLayout();
      return true;
    }
    if (!draft_.empty()) {
      if (e.key == 8) {
        draft_.pop_back();
        draftValue_=detail::parseSpinDecimal(draft_);
        invalidateLayout();
        return true;
      }
      if (e.key == 13 || e.key == 27) {
        const auto candidate = e.key == 13 ? draftValue_ : std::nullopt;
        cancelEdit();
        if (candidate) change(*candidate);
        return true;
      }
    }
    if (!adjust(e)) {
      return false;
    }
    cancelEdit();
    return true;
  }

  void SpinBox::paint(graphics::Canvas& c) const {
    paintFrame(c);
    auto s = style();
    auto r = content();
    float edge = std::min(24.f, r.width / 2), y = r.y + r.height / 2;
    c.save();
    c.clipRect(r);
    for (int sign : {-1, 1}) {
      float x = sign < 0 ? r.x + edge / 2 : r.x + r.width - edge / 2;
      auto ink=s.foreground;
      if (s.widgetTheme && sign == pressed_) {
        auto layer = themeMix(s.background, s.foreground, s.widgetTheme->pressedOpacity);
        if(auto palette=detail::ForcedPaletteAccess::automatic(context_,s)) {
          layer=*palette->get(detail::SystemColor::Highlight);
          ink=*palette->get(detail::SystemColor::HighlightText);
        }
        c.drawRoundedRect({x-edge/2, r.y, edge, r.height}, s.radius, {layer});
      }
      c.drawRect({x - 5, y - 1, 10, 2}, {ink});
      if (sign > 0) {
        c.drawRect({x - 1, y - 5, 2, 10}, {ink});
      }
    }
    c.clipRect({r.x + edge, r.y, r.width - 2 * edge, r.height});
    c.drawText(layout_,
      {r.x + (r.width - layout_.size.width) / 2, y - layout_.size.height / 2},
      s.foreground);
    c.restore();
  }

  Size Separator::measureContent(Size, text::TextLayoutEngine&) {
    return orientation_ == Orientation::Horizontal ? Size{16, 1} : Size{1, 16};
  }

  void Separator::paint(graphics::Canvas& c) const {
    paintFrame(c);
    auto r = content();
    if (orientation_ == Orientation::Horizontal) {
      r.y += detail::inner(r.height, 1) / 2;
      r.height = std::min(1.f, r.height);
    } else {
      r.x += detail::inner(r.width, 1) / 2;
      r.width = std::min(1.f, r.width);
    }
    c.drawRect(r, {style().foreground});
  }
}  // namespace ladybyte::ui
