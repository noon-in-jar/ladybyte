#include "forced_palette_access.h"
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/text_input.h>
#include <ladybyte/ui/spin_box.h>
#include <ladybyte/ui/combo_box.h>
#include <ladybyte/ui/check_box.h>
#include <ladybyte/ui/radio_button.h>
#include <ladybyte/ui/progress_bar.h>
#include <ladybyte/ui/dialog.h>
#include <ladybyte/ui/detail/rich_css.h>

#include <algorithm>
#include <cmath>

#include "layout.h"

namespace ladybyte::ui {
  using namespace detail;

  namespace {
    using Radii = CornerRadii;

    struct Edge {
        float width;
        BorderStyle style;
        Color color;
        bool operator==(const Edge&) const = default;
    };

    Edge resolveLine(const Line& line,
      float width,
      BorderStyle fallback,
      Color color,
      Color foreground) {
      auto style = line.style.value_or(fallback);
      bool visible = style != BorderStyle::None && style != BorderStyle::Hidden;
      return {visible ? line.width.value_or(width) : 0.f,
        style,
        line.currentColor ? foreground : line.color.value_or(color)};
    }

    // Collapse uniform values onto the original fields so existing transitions still apply.
    void resolveFrame(Style& s) {
      auto& frame = s.frame;
      std::array<Edge, 4> edges;
      for (size_t i = 0; i < 4; i++) {
        auto& line = frame.sides[i];
        bool explicitStyle = line.style.has_value();
        edges[i] = resolveLine(line,
          explicitStyle && !s.borderWidth ? 3.f : s.borderWidth,
          BorderStyle::Solid,
          explicitStyle ? s.foreground : s.border,
          s.foreground);
      }
      s.borderWidth = edges[0].width;
      s.border = edges[0].color;
      auto radius = s.radius;
      s.radius = frame.corners[0].value_or(radius);
      for (size_t i = 0; i < 4; i++) {
        auto& line = frame.sides[i];
        if (line.width && !line.style) {
          line.style = BorderStyle::Solid;
        }
        if (edges[i].width == s.borderWidth) {
          line.width.reset();
        } else {
          line.width = edges[i].width;
        }
        if (edges[i].color == s.border) {
          line.color.reset();
        } else {
          line.color = edges[i].color;
        }
        auto& corner = frame.corners[i];
        if(frame.radiusAxes[i].relativeOrElliptical()) {
          corner=corner.value_or(radius);
          continue;
        }
        if (corner.value_or(radius) == s.radius) {
          corner.reset();
        } else {
          corner = corner.value_or(radius);
        }
      }
    }

    // The resolved frame has already collapsed equal sides into its
    // legacy border field. Project paint only, never widths, offsets,
    // radius, dashed/dotted patterns or hidden side geometry.
    void forceFrame(Style& s,const ForcedPalette& palette,ForcedInkKind kind,State interaction) {
      using C=SystemColor;
      const auto ink=s.foreground;
      const bool control=kind==ForcedInkKind::Button||kind==ForcedInkKind::Field;
      const bool legacyFocus=interaction.focusVisible&&!s.widgetTheme;
      const auto borderRole=legacyFocus?C::Highlight:interaction.disabled&&control?C::GrayText:
        control?C::ButtonBorder:s.forcedUsedInkRole.value_or(C::CanvasText);
      const auto authorBorder=s.border;
      std::array<Color,4> sides;
      for(std::size_t i=0;i<sides.size();++i) {
        const auto& line=s.frame.sides[i];
        if(line.computedSystem)sides[i]=*palette.get(*line.computedSystem);
        else if(line.currentColor)sides[i]=ink;
        else if(s.forcedColorAdjust==ForcedColorAdjust::Auto)sides[i]=*palette.get(borderRole);
        else sides[i]=line.color.value_or(authorBorder);
      }
      s.border=sides[0];
      for(std::size_t i=0;i<sides.size();++i)
        s.frame.sides[i].color=sides[i]==s.border?std::nullopt:std::optional(sides[i]);
      auto& outline=s.frame.outline;
      if(outline.computedSystem)outline.color=palette.get(*outline.computedSystem);
      else if(outline.currentColor)outline.color=ink;
      else if(s.forcedColorAdjust==ForcedColorAdjust::Auto)outline.color=interaction.focusVisible?
        palette.get(C::Highlight):palette.get(s.forcedUsedInkRole.value_or(C::CanvasText));
    }

    Edge edge(const Style& s, size_t i) {
      auto& line = s.frame.sides[i];
      return resolveLine(line,
        std::max(0.f, s.borderWidth),
        BorderStyle::Solid,
        s.border,
        s.foreground);
    }

    Insets borderInsets(const Style& s) {
      // Native theme strokes remain decorative, including the default focus indicator.
      if (std::ranges::none_of(s.frame.sides, [](const Line& line) { return line.style.has_value(); })) {
        return {};
      }
      return {edge(s, 3).width, edge(s, 0).width, edge(s, 1).width, edge(s, 2).width};
    }

    Insets contentInsets(const Style& s) {
      const auto p = s.padding;
      const auto b = borderInsets(s);
      return {p.left + b.left, p.top + b.top, p.right + b.right, p.bottom + b.bottom};
    }

    Radii normalized(Rect rect, Radii radii) {
      return normalizeCornerRadii({rect.width,rect.height},radii);
    }

    graphics::Paint stroke(Edge e) {
      graphics::Paint paint{e.color, e.width, graphics::PaintStyle::Stroke};
      if (e.style == BorderStyle::Dashed) {
        paint.dashes = {3. * e.width, 3. * e.width};
      }
      if (e.style == BorderStyle::Dotted) {
        paint.cap = graphics::Cap::Round;
        paint.dashes = {0., 2. * e.width};
      }
      return paint;
    }

    // Split each corner at 45 degrees. Both adjacent sides share the same endpoints.
    struct Contour {
        Rect rect;
        Radii radii;

        void side(graphics::Path& path, size_t i, bool start, bool reverse = false) const {
          constexpr Vec2 inward[] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
          auto [x, y, w, h] = rect;
          Vec2 corners[] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
          auto a = reverse ? (i + 1) % 4 : i;
          auto b = reverse ? i : (i + 1) % 4;
          auto normal = inward[i];
          auto along = inward[(i + (reverse ? 1 : 3)) % 4];
          constexpr float diagonal = .70710678f, handle = .26521649f;
          const auto r = radii[a], t = radii[b];
          const Vec2 ra{r.x,r.y}, rb{t.x,t.y};
          auto from = corners[a] + (along + normal) * ra * (1 - diagonal);
          auto first = corners[a] + along * ra;
          auto last = corners[b] - along * rb;
          auto to = corners[b] + (normal - along) * rb * (1 - diagonal);
          if (start) {
            path.moveTo(from);
          } else {
            path.lineTo(from);
          }
          if (r.x > 0 && r.y > 0) {
            path.curveTo(from + (along - normal) * ra * (handle * diagonal),
              first - along * ra * handle,
              first);
          }
          path.lineTo(last);
          if (t.x > 0 && t.y > 0) {
            path.curveTo(last + along * rb * handle,
              to - (along + normal) * rb * (handle * diagonal),
              to);
          }
        }
    };

    void shape(graphics::Canvas& canvas, Contour contour, graphics::Paint paint) {
      if (contour.rect.empty()) {
        return;
      }
      auto r = normalized(contour.rect, contour.radii);
      if (r[0].x == r[0].y && r[0] == r[1] && r[0] == r[2] && r[0] == r[3]) {
        canvas.drawRoundedRect(contour.rect, r[0].x, paint);
        return;
      }
      contour.radii = r;
      graphics::Path path;
      for (size_t i = 0; i < 4; i++) {
        contour.side(path, i, i == 0);
      }
      path.close();
      canvas.drawPath(std::move(path), paint);
    }

    Rect expand(Rect r, float d) {
      return {r.x - d, r.y - d, r.width + 2 * d, r.height + 2 * d};
    }

    void paintEdges(graphics::Canvas& canvas, Contour outer, const Style& s) {
      std::array<Edge, 4> edges;
      for (size_t i = 0; i < 4; i++) {
        edges[i] = edge(s, i);
      }
      auto [x, y, w, h] = outer.rect;
      auto e = edges[0];
      if(std::ranges::none_of(edges,[](auto edge){return edge.width>0;}))return;
      const bool circular=std::ranges::all_of(outer.radii,[](auto r){return r.x==r.y;});
      if (circular && e == edges[1] && e == edges[2] && e == edges[3] && e.width < std::min(w, h)) {
        if (e.width > 0) {
          shape(canvas, {expand(outer.rect, -e.width / 2), outer.radii}, stroke(e));
        }
        return;
      }
      auto insetContour = [&](float fraction) {
        float top = edges[0].width, right = edges[1].width, bottom = edges[2].width,
              left = edges[3].width;
        float sx = fraction * w / std::max(w, left + right),
              sy = fraction * h / std::max(h, top + bottom);
        Rect rect{x + left * sx,
          y + top * sy,
          std::max(0.f, w - (left + right) * sx),
          std::max(0.f, h - (top + bottom) * sy)};
        auto radii = outer.radii;
        for (size_t i = 0; i < 4; i++) {
          const auto h=i==0||i==3?left:right;
          const auto v=i<2?top:bottom;
          radii[i]={inner(radii[i].x,h*sx),inner(radii[i].y,v*sy)};
          if(radii[i].x==0||radii[i].y==0)radii[i]={};
        }
        return Contour{rect, normalized(rect, radii)};
      };
      auto inside = insetContour(1), middle = insetContour(.5f);
      canvas.save();
      canvas.clipRect(outer.rect);
      for (size_t i = 0; i < 4; i++) {
        auto line = edges[i];
        if (line.width <= 0) {
          continue;
        }
        graphics::Path path;
        if (line.style == BorderStyle::Solid) {
          outer.side(path, i, true);
          inside.side(path, i, false, true);
          path.close();
          canvas.drawPath(std::move(path), {line.color});
        } else {
          middle.side(path, i, true);
          canvas.drawPath(std::move(path), stroke(line));
        }
      }
      canvas.restore();
    }
  }  // namespace

  void detail::paintCornerBackground(graphics::Canvas& canvas,Rect bounds,const Frame& frame,Color color) {
    shape(canvas,{bounds,resolveCornerRadii(frame,{bounds.width,bounds.height})},{color});
  }

  bool Element::focusable() const {
    return focusable_.value_or(hasInlineLinks() || (!isPanelType(type_)
      && type_ != Type::Label && type_ != Type::ProgressBar && type_ != Type::Meter && !isRuleType(type_) && !isTextBlock(type_)
      && interactive()));
  }

  void Element::setFocusable(std::optional<bool> value) {
    focusable_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  void Element::setAutoFocus(bool value) {
    if (autoFocus_ == value) {
      return;
    }
    pendingAuto_ = autoFocus_ = value;
    if (context_) {
      context_->focus_.refresh();
    }
  }

  bool Element::capturePointer() {
    if (!context_ || context_->hover_ != this || (context_->capture_ && !hasPointerCapture())) {
      return false;
    }
    context_->capture_ = this;
    invalidatePaint();
    return true;
  }

  bool Element::hasPointerCapture() const {
    return context_ && context_->capture_ == this;
  }

  void Element::releasePointer() {
    if (hasPointerCapture()) {
      context_->capture_ = nullptr;
      invalidatePaint();
    }
  }

  bool Element::requestFocus() {
    return context_ && context_->focus_.requestFocus(*this);
  }

  void Element::clearFocus() {
    if (isFocused()) {
      context_->focus_.clearFocus();
    }
  }

  bool Element::isFocused() const {
    return context_ && context_->focus_.focused() == this;
  }

  bool Element::focusVisible() const {
    return isFocused() && context_->focus_.reason() != FocusReason::Pointer;
  }

  bool Element::focusWithin() const {
    if (context_) {
      for (auto* p = context_->focus_.focused(); p; p = p->parent()) {
        if (p == this) {
          return true;
        }
      }
    }
    return false;
  }

  State Element::state() const {
    bool disabled = false;
    for (auto* p = this; p; p = p->parent_) {
      disabled |= !p->enabled_;
    }
    State result{context_ && context_->hover_ == this,
      context_ && context_->capture_ == this,
      isFocused(),
      disabled,
      checked(),
      focusVisible(),
      focusWithin()};
    if(context_) {
      result.cssHovered=context_->cssPointerWithin(this,context_->cssHover_);
      result.cssActive=context_->cssPointerWithin(this,context_->cssActive_);
    }
    if(auto* input=dynamic_cast<const TextInput*>(this)) {
      result.readOnly=input->readOnly();
      result.required=input->required();
      result.validation=input->validationState();
      result.validationInteracted=input->validationInteracted();
      result.placeholderShown=input->hasPlaceholder()&&input->value().empty()&&input->editor().preedit().empty();
    }
    if(auto* check=dynamic_cast<const CheckBox*>(this)) {
      result.indeterminate=check->indeterminate();
      result.defaultControl=check->defaultChecked();
    }
    if(auto* radio=dynamic_cast<const RadioButton*>(this))result.defaultControl=radio->defaultChecked();
    if(auto* progress=dynamic_cast<const ProgressBar*>(this))result.indeterminate=progress->indeterminate();
    if(type_==Type::Slider)result.rangeConstraint=RangeConstraintState::InRange;
    else if(auto* spin=dynamic_cast<const SpinBox*>(this))result.rangeConstraint=spin->rangeConstraintState();
    if(type_==Type::Form||type_==Type::Fieldset) {
      // Aggregate authored controls, including nested component scopes.
      // No style lookup or custom validation callbacks during this walk.
      auto collect=[&](auto&& self,const Element& node)->ValidationState {
        if(!node.ownEnabled())return ValidationState::Valid;
        if(auto* input=dynamic_cast<const TextInput*>(&node))
          return input->readOnly()?ValidationState::Valid:input->validationState();
        auto combined=ValidationState::Valid;
        if(auto* panel=dynamic_cast<const Panel*>(&node))for(const auto& child:panel->children_) {
          combined=combineValidity(combined,self(self,*child));
          if(combined==ValidationState::Invalid)break;
        }
        return combined;
      };
      result.validation=disabled?ValidationState::Valid:collect(collect,*this);
    }
    if(type_==Type::Details)result.open=disclosureOpen_;
    else if(auto* combo=dynamic_cast<const ComboBox*>(this))
      result.open=context_&&combo->isOpen()&&!disabled&&effectivelyVisible();
    else if(auto* dialog=dynamic_cast<const Dialog*>(this)) {
      result.open=context_&&dialog->isOpen()&&effectivelyVisible();
      result.modal=result.open&&dialog->modal();
    } else if(type_==Type::Popup&&!dynamic_cast<const detail::ControlPopup*>(this))
      result.popoverOpen=context_&&visible_&&effectivelyVisible();
    return result;
  }

  Style Element::style() const { return style(containingReference_); }

  Style Element::style(SizeReference containingBlock) const {
    const auto interaction = state();
    auto s =
      context_ ? context_->theme_.resolve(type_, interaction) : Theme{}.resolve(type_, interaction);
    s.margin = s.margin.value_or(box_.margin);
    if (context_ && context_->root_.get() == this && isSemanticContainer(type_) && context_->theme_.palette)
      s.background = context_->theme_.palette->surface;
    if (context_) {
      s.direction = context_->direction();
      context_->cascade(*this, s,nullptr,containingBlock);
      // MenuBar is excluded from author CSS, but its paint must honor the
      // inherited accessibility opt-out without applying other CSS rules.
      if(type_==Type::MenuBar&&parent_&&ForcedPaletteAccess::palette(context_))
        s.forcedColorAdjust=parent_->style().forcedColorAdjust;
    } else {
      applyInlineCss(s,containingBlock);
    }
    if (font_) {
      const auto cssLine=s.font.lineHeight;
      s.font = *font_;
      if(!s.font.lineHeight)s.font.lineHeight=cssLine;
    }
    s.font.rightToLeft = s.textDirection ? std::optional(*s.textDirection == Direction::RightToLeft) : std::nullopt;
    s.font.fallbackRightToLeft = s.direction == Direction::RightToLeft;
    if (scrollable_) {
      s.scrollable = *scrollable_;
      s.scrollX = *scrollable_;
      s.scrollY = *scrollable_;
    }
    if (padding_) {
      s.padding = *padding_;
    }
    if (background_) {
      s.background = *background_;
      s.backgroundCurrentColor=false;
      s.backgroundComputedSystem.reset();
    }
    resolveFrame(s);
    if (context_) {
      animate(s);
    }
    if(s.backgroundCurrentColor)s.background=s.foreground;
    // Test-injected ordinary used paint only. The computed cascade above
    // remains unchanged; widget/pseudo/inline paths will be integrated
    // before native forced-colors media can be activated.
    if(auto palette=ForcedPaletteAccess::palette(context_)) {
      ForcedInkKind kind=ForcedInkKind::Canvas;
      switch(type_) {
        case Type::Button:case Type::Summary:case Type::ComboBox:case Type::Select:
        case Type::CheckBox:case Type::RadioButton:case Type::Switch:case Type::FileInput:
        case Type::ColorPicker:case Type::DatePicker:
          kind=ForcedInkKind::Button;break;
        case Type::TextInput:case Type::TextArea:case Type::SpinBox:
          kind=ForcedInkKind::Field;break;
        default:break;
      }
      const auto role=interaction.disabled?ForcedInkKind::Disabled:kind;
      std::optional<ForcedPaintColor> parentInk;
      if(s.foregroundInherits&&parent_) {
        const auto parentStyle=parent_->style();
        parentInk=ForcedPaintColor{parentStyle.foreground,parentStyle.forcedUsedInkRole};
      }
      if(auto ink=forcedWidgetInk(*palette,s.forcedColorAdjust,s.foreground,s.foregroundComputedSystem,
          kind,interaction.disabled,s.foregroundInherits,parentInk)) {
        const auto authorBackground=s.background;
        const auto authorForeground=s.foreground;
        s.foreground=ink->color;s.forcedUsedInkRole=ink->role;
        if(auto fill=forcedWidgetBackground(*palette,s.forcedColorAdjust,authorBackground,
              s.backgroundComputedSystem,*ink,kind))s.background=fill->color;
        // Opted-out currentColor follows the used color per the property;
        // forced auto backgrounds must retain the paired role instead.
        if(s.backgroundCurrentColor&&s.forcedColorAdjust!=ForcedColorAdjust::Auto)
          s.background=s.foreground;
        // The frame retains the author-projected geometry. Use palette
        // roles for actual paints, including keyboard focus treatment.
        forceFrame(s,*palette,kind,interaction);
        // Presentation nodes retain their own computed system role and
        // inherit used host ink only when color really inherits.
        for(auto& generated:s.generatedText)if(generated.present) {
          const auto adjust=generated.adjustment.value_or(s.forcedColorAdjust);
          auto pseudo=forcedInk(*palette,adjust,
            generated.color.value_or(authorForeground),
            generated.colorInherits?s.foregroundComputedSystem:generated.colorRole,role,generated.colorInherits,*ink);
          if(!pseudo)continue;
          generated.color=pseudo->color;
          if(generated.background) {
            if(generated.backgroundCurrentColor&&adjust!=ForcedColorAdjust::Auto)
              generated.background=pseudo->color;
            else if(auto fill=forcedBackground(*palette,adjust,*generated.background,
                generated.backgroundRole,*pseudo,kind))generated.background=fill->color;
          }
        }
        if(s.markerColor)if(auto marker=forcedInk(*palette,s.forcedColorAdjust,*s.markerColor,
            s.markerComputedSystem,role))s.markerColor=marker->color;
        // The placeholder UA role is GrayText, even when an arbitrary
        // inherited author color is forced; inherited system keywords are
        // kept, and preserve-parent-color still inherits actual used ink.
        const auto placeholderAdjust=s.placeholderForcedColorAdjust.value_or(s.forcedColorAdjust);
        if(auto hint=forcedInk(*palette,placeholderAdjust,
            s.placeholderPseudoInherits?authorForeground:s.placeholder,
            s.placeholderPseudoInherits?s.foregroundComputedSystem:s.placeholderComputedSystem,
            ForcedInkKind::Disabled,
            s.placeholderPseudoInherits&&placeholderAdjust==ForcedColorAdjust::PreserveParentColor,*ink))
          s.placeholder=hint->color;
        if(s.widgetTheme)s.widgetTheme->placeholder=s.placeholder;
        if(type_==Type::Dialog) {
          const auto& backdrop=s.backdropPresentation;
          const auto adjust=backdrop.adjustment.value_or(s.forcedColorAdjust);
          auto pseudo=forcedInk(*palette,adjust,backdrop.foreground.value_or(authorForeground),
              backdrop.foregroundInherits?s.foregroundComputedSystem:backdrop.foregroundRole,
              ForcedInkKind::Canvas,backdrop.foregroundInherits,*ink);
          if(pseudo) {
            if(backdrop.currentColor&&adjust!=ForcedColorAdjust::Auto)
              s.backdropColor=pseudo->color;
            else if(s.backdropColor||adjust==ForcedColorAdjust::Auto)
              if(auto fill=forcedBackground(*palette,adjust,
                  s.backdropColor.value_or(Color{0,0,0,90}),backdrop.role,*pseudo))
                s.backdropColor=fill->color;
          }
        }
        if(s.forcedColorAdjust==ForcedColorAdjust::Auto) {
          using C=SystemColor;
          if(s.widgetTheme) {
            auto& w=*s.widgetTheme; // local copy, never mutate the Theme
            w.foreground=s.foreground;w.background=s.background;w.border=s.border;
            w.placeholder=s.placeholder;
            const bool checked=interaction.checked||interaction.indeterminate;
            w.indicator=*palette->get(interaction.disabled?C::GrayText:checked?C::Highlight:C::ButtonText);
            w.onIndicator=*palette->get(interaction.disabled?C::ButtonFace:checked?C::HighlightText:C::ButtonFace);
            w.inactiveTrack=*palette->get(C::ButtonFace);
          }
        }
      }
    }
    return s;
  }

  void Element::setDirection(std::optional<Direction> value) {
    if (direction_ == value) return;
    direction_ = value;
    invalidateLayout();
  }

  void Element::setLanguage(std::optional<std::string> value) {
    if (language_ == value) return;
    language_ = std::move(value);
    invalidateLayout();
  }

  void Element::setId(std::string id) {
    id_ = std::move(id);
    invalidateLayout();
  }

  void Element::setFormName(std::string name) {
    if(formName_==name)return;
    formName_=std::move(name);invalidateLayout();
  }

  void Element::setDataAttributes(DataAttributes value) {
    auto next=detail::normalizeDataAttributes(std::move(value));
    if(next==dataAttributes_)return;
    dataAttributes_=std::move(next);invalidateLayout();
  }

  void Element::setClasses(std::vector<std::string> classes) {
    classes_ = std::move(classes);
    invalidateLayout();
  }

  void Element::checkMutation() const {
    if (context_) {
      context_->checkMutation();
    } else if (core::EventDispatcher::dispatching()) {
      throw std::logic_error("Defer removal until dispatch returns");
    }
  }

  void Element::attach(Context* c) {
    containingReference_={};contentReference_={};
    if (context_ != c) {
      transitions_.reset();
      image_.reset();
      imageRevision_ = 0;
      scoped_.clear();
      context_ = c;
      if (c && scope_) {
        setStyleScope(*scope_);
      }
    }
    if (auto* popup = controlPopup()) {
      Element* child = popup;
      child->parent_ = this;
      child->attach(c);
    }
    pendingAuto_ = autoFocus_;
  }

  void Element::invalidateLayout() {
    if (context_) {
      context_->layoutDirty_ = true;
    }
    invalidatePaint();
  }

  void Element::invalidatePaint() {
    if (context_) {
      context_->invalidatePaint();
    }
  }

  void Element::setBox(Box b) {
    validateBox(b);
    box_ = b;
    invalidateLayout();
  }

  void Element::setPadding(Insets p) {
    padding_ = p;
    invalidateLayout();
  }

  void Element::setBackground(Color c) {
    background_ = c;
    invalidatePaint();
  }

  void Element::setDisclosureOpen(bool value) {
    if(type_!=Type::Details) throw std::invalid_argument("Expected Details");
    if(disclosureOpen_==value) return;
    disclosureOpen_=value;
    auto alive=lifetime();
    if(context_ && !value) {
      auto children=static_cast<Panel*>(this)->childElements();
      Element* summary=nullptr;
      bool focusedBody=false;
      for(auto* child:children) {
        if(child->widgetType()==Type::Summary) {summary=child;continue;}
        for(auto* p=context_->focus_.focused();p;p=p->parent())
          if(p==child) {focusedBody=true;break;}
        context_->forget(child);
        if(alive.expired()) return;
      }
      context_->dismissChildren(*this,DismissReason::ParentClosed);
      if(alive.expired()) return;
      if(focusedBody && summary) summary->requestFocus();
      if(alive.expired()) return;
      context_->focus_.refresh();
      if(alive.expired()) return;
    }
    invalidateLayout();
  }

  void Element::setVisible(bool value) {
    visible_ = value;
    if (!value && context_) {
      context_->forget(this);
      context_->dismissChildren(*this, DismissReason::ParentClosed);
    }
    if (context_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
  }

  void Element::setEnabled(bool value) {
    enabled_ = value;
    if (!value && context_) {
      context_->forget(this);
    }
    if (context_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
  }

  Size Element::measure(Constraints c, text::TextLayoutEngine& text, SizeReference containingBlock, SizeReference assigned) {
    containingReference_=containingBlock;
    auto s = style(containingBlock);
    arrangedBox_ = box_;
    auto& limits = arrangedBox_.limits;
    BasicCssStyle sizing;
    if (s.minimumHeight > 0) sizing.themeMinimumHeight=s.minimumHeight;
    sizing.width=s.width; sizing.height=s.height;
    sizing.minWidth=s.minWidth; sizing.maxWidth=s.maxWidth;
    sizing.minHeight=s.minHeight; sizing.maxHeight=s.maxHeight;
    sizing.percentages=s.percentages;
    limits=sizing.resolvedConstraints(limits,containingBlock);
    if (s.alignSelf) arrangedBox_.align=*s.alignSelf;
    if (s.margin) {
      arrangedBox_.margin = *s.margin;
    }
    scrolling_ = s.scrollable;
    scrollingX_ = s.scrollX;
    scrollingY_ = s.scrollY;
    auto insets = contentInsets(s);
    contentReference_=detail::definiteContentReference(limits,c,insets,assigned);
    auto max = inset(constrain(c.max, limits), insets);
    if (scrollsHorizontally()) max.width = unbounded;
    if (scrollsVertically()) max.height = unbounded;
    extent_ = measureContent(max, text);
    desired_ = constrain(constrain(outer(extent_, insets), limits), c);
    return desired_;
  }

  void Element::arrange(Rect r) {
    inlineFragments_.reset();
    bounds_ = r;
    auto view = content();
    const bool generated=generatedInlineTextHost(type_)&&!layout_.runs.empty();
    if ((type_ == Type::Label || type_ == Type::Summary || type_ == Type::Element || isPanelType(type_) || isSemanticText(type_)) && (!text_.empty()||generated))
      layout_ = layout_.aligned(view.width);
    limit_ = {scrollsHorizontally() ? inner(extent_.width, view.width) : 0.f,
      scrollsVertically() ? inner(extent_.height, view.height) : 0.f};
    if (pendingScroll_) {
      scroll_ = *pendingScroll_;
      pendingScroll_.reset();
    }
    scroll_.x = std::min(scroll_.x, limit_.x);
    scroll_.y = std::min(scroll_.y, limit_.y);
  }

  Rect Element::paddingBox() const {
    const auto p = borderInsets(style());
    auto [x, y, w, h] = bounds_;
    const auto size = inset({w, h}, p);
    return {x + p.left, y + p.top, size.width, size.height};
  }

  Rect Element::contentBox(Rect bounds) const {
    auto p = contentInsets(style());
    auto [x, y, w, h] = bounds;
    auto size = inset({w, h}, p);
    return {x + p.left, y + p.top, size.width, size.height};
  }

  Rect Element::content() const {
    return contentBox(bounds_);
  }

  void Element::paintFrame(graphics::Canvas& canvas) const {
    auto s = style();
    if (bounds_.empty()) {
      return;
    }
    Contour outer{bounds_, resolveCornerRadii(s.frame,{bounds_.width,bounds_.height},s.radius)};
    if (s.background.alpha) {
      shape(canvas, outer, {s.background});
    }
    if (s.backgroundImage) {
      auto size = s.backgroundImage->size();
      canvas.drawImage(s.backgroundImage, {0, 0, size.width, size.height}, bounds_);
    }
    paintEdges(canvas, outer, s);
    auto outline = resolveLine(s.frame.outline, 3, BorderStyle::None, s.foreground, s.foreground);
    if (outline.width > 0) {
      float d = s.frame.offset.value_or(0) + outline.width / 2;
      for (auto& r : outer.radii) {
        if (r.x > 0 && r.y > 0) {
          r={std::max(0.f,r.x+d),std::max(0.f,r.y+d)};
          if(r.x==0||r.y==0)r={};
        }
      }
      shape(canvas, {expand(bounds_, d), outer.radii}, stroke(outline));
    }
  }

  void Element::paint(graphics::Canvas& canvas) const {
    paintFrame(canvas);
    auto s = style();
    if (!text_.empty()||(generatedInlineTextHost(type_)&&
       (!s.generatedText[0].text.empty()||!s.generatedText[1].text.empty()))) {
      auto r = content();
      float dx = type_ == Type::Button ? inner(r.width, layout_.size.width) / 2 : 0;
      float dy = isPanelType(type_)
        ? 0
        : inner(r.height, layout_.size.height) / 2;
      canvas.save();
      canvas.clipRect(r);
      const Vec2 origin{r.x + dx - scroll_.x, r.y + dy - scroll_.y};
      if (hasInlineLinks() && focusVisible()) {
        auto links = richText_->links();
        if (focusedLink_ < links.size()) {
          const auto& link = links[focusedLink_];
          for (auto rect : layout_.selection(generatedPrefixBytes_+link.start,generatedPrefixBytes_+link.end)) {
            // A focus ring surrounds each visual fragment of a wrapped link.
            rect.x += origin.x; rect.y += origin.y;
            constexpr float line = 1.f;
            canvas.drawRect({rect.x, rect.y, rect.width, line}, {s.foreground});
            canvas.drawRect({rect.x, rect.y + rect.height - line, rect.width, line}, {s.foreground});
            canvas.drawRect({rect.x, rect.y, line, rect.height}, {s.foreground});
            canvas.drawRect({rect.x + rect.width - line, rect.y, line, rect.height}, {s.foreground});
          }
        }
      }
      canvas.drawText(layout_, origin, s.foreground);
      canvas.restore();
    }
  }

  void Element::setScrollable(bool enabled) {
    scrollable_ = enabled;
    invalidateLayout();
  }

  bool Element::scrollTo(Vec2 offset) {
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) {
      throw std::invalid_argument("Invalid scroll offset");
    }
    Vec2 next{std::clamp(offset.x, 0.f, limit_.x), std::clamp(offset.y, 0.f, limit_.y)};
    if (next == scroll_) {
      return false;
    }
    scroll_ = next;
    invalidateLayout();
    return true;
  }

  bool Element::scrollIntoView() {
    return scrollIntoView(0);
  }

  bool Element::scrollIntoView(float margin) {
    if (!std::isfinite(margin) || margin < 0) {
      throw std::invalid_argument("Invalid scroll margin");
    }
    bool changed = false;
    auto r = bounds();
    auto delta = [](float x, float w, float start, float size) {
      return x < start || w > size ? x - start : std::max(0.f, x + w - start - size);
    };
    if (dynamic_cast<Portal*>(this)) return false;
    for (auto* p = parent(); p; p = p->parent()) {
      if (dynamic_cast<Portal*>(p) && !p->scrolling_) break;
      if (type_ == Type::ScrollBar && p == parent()) {
        continue;
      }
      if (!p->scrolling_) {
        continue;
      }
      auto v = p->content();
      auto before = p->scrollOffset();
      float dx = std::min(margin, std::max(0.f, (v.width - r.width) / 2));
      float dy = std::min(margin, std::max(0.f, (v.height - r.height) / 2));
      changed |= p->scrollTo(before + Vec2{delta(r.x - dx, r.width + 2 * dx, v.x, v.width),
        delta(r.y - dy, r.height + 2 * dy, v.y, v.height)});
      r.x += before.x - p->scroll_.x;
      r.y += before.y - p->scroll_.y;
      if (dynamic_cast<Portal*>(p)) break;
    }
    return changed;
  }

  bool Element::deliver(const Input& e) {
    if (e.action == Action::Down) {
      events.publish(PointerDown{e});
    } else if (e.action == Action::Move) {
      events.publish(PointerMove{e});
    } else if (e.action == Action::Up) {
      events.publish(PointerUp{e});
    } else {
      events.publish(e);
    }
    if (e.action == Action::Wheel && scrolling_ && scrollTo(scroll_ + e.delta)) {
      return true;
    }
    return handleInlineLink(e) || onEvent(e);
  }

  Element* Element::hit(Vec2 p) {
    return effectivelyVisible() && enabled_ && interactive() && bounds_.contains(p) ? this : nullptr;
  }

  Element* Element::cssHit(Vec2 p) {
    return effectivelyVisible()&&!isTableMetadata(type_)&&bounds_.contains(p) ? this : nullptr;
  }

  std::optional<std::size_t> Element::inlineLinkAt(Vec2 point) const {
    if (!hasInlineLinks()) return {};
    auto view = content();
    if (!view.contains(point)) return {};
    point.x -= view.x - scroll_.x;
    point.y -= view.y + inner(view.height, layout_.size.height) / 2 - scroll_.y;
    auto links = richText_->links();
    for (std::size_t i = 0; i < links.size(); ++i)
      for (auto rect : layout_.selection(generatedPrefixBytes_+links[i].start,generatedPrefixBytes_+links[i].end))
        if (rect.contains(point)) return i;
    return {};
  }

  std::size_t Element::inlineNodeAt(Vec2 point) const {
    if(!richText_||!context_||!context_->pointerAffectsStyle(this,this))return 0;
    auto view=content();
    if(!view.contains(point))return 0;
    point.x-=view.x-scroll_.x;
    point.y-=view.y+inner(view.height,layout_.size.height)/2-scroll_.y;
    if(!inlineFragments_) {
      inlineFragments_.emplace();
      const auto geometry=richText_->inlineGeometry();
      // Ruby's nested authored nodes take precedence over its outer
      // group, just as ordinary inline descendants precede ancestors.
      for(const auto& row:geometry.rubyRows)
        for(auto rect:layout_.rubyRowSelection(generatedPrefixBytes_+row.objectStart,row.annotation,row.range.start,row.range.end))
          if(!rect.empty())inlineFragments_->emplace_back(row.range.ordinal,rect);
      for(const auto& range:geometry.outer)
        for(auto rect:layout_.selection(generatedPrefixBytes_+range.start,generatedPrefixBytes_+range.end))
          if(!rect.empty())inlineFragments_->emplace_back(range.ordinal,rect);
    }
    for(const auto& [ordinal,rect]:*inlineFragments_)
      if(rect.contains(point))return ordinal;
    return 0;
  }

  void Element::setFocusedInlineLink(std::size_t index) {
    if(focusedLink_==index)return;
    focusedLink_=index;
    if(context_&&context_->focusAffectsLayout(this))invalidateLayout();
    else invalidatePaint();
  }

  // The host owns focus traversal and painting, but the selected link is the
  // authored focus target. Only focus-within propagates to the host in CSS.
  State Element::cssSelectorState() const {
    auto result=state();
    if(result.focused&&hasInlineLinks())result.focused=result.focusVisible=false;
    return result;
  }

  void Element::selectInlineLink(bool last) {
    if (!hasInlineLinks()) return;
    auto links = richText_->links();
    setFocusedInlineLink(last ? links.size() - 1 : 0);
  }

  bool Element::moveInlineLink(bool reverse) {
    if (!hasInlineLinks()) return false;
    auto count = richText_->links().size();
    if ((reverse && focusedLink_ == 0) || (!reverse && focusedLink_ + 1 >= count)) return false;
    setFocusedInlineLink(reverse ? focusedLink_-1 : focusedLink_+1);
    pressedLink_.reset(); linkKeyDown_ = false;
    invalidatePaint();
    return true;
  }

  bool Element::handleInlineLink(const Input& e) {
    if (!hasInlineLinks()) return false;
    if (e.action == Action::Focus) selectInlineLink(false);
    if (e.action == Action::Blur || e.action == Action::Cancel) {
      pressedLink_.reset(); linkKeyDown_ = false;
    }
    if (e.action == Action::Down) {
      pressedLink_ = inlineLinkAt(e.position);
      if (pressedLink_) { setFocusedInlineLink(*pressedLink_); return true; }
    }
    auto activate = [&](std::size_t index) {
      auto links = richText_->links();
      if (index >= links.size() || state().disabled || !effectivelyVisible()) return false;
      events.publish(LinkActivated(links[index].href, index));
      return true;
    };
    if (e.action == Action::Up) {
      auto pressed = std::exchange(pressedLink_, std::nullopt);
      if (pressed && pressed == inlineLinkAt(e.position)) return activate(*pressed);
    }
    if (isFocused() && (e.key == 13 || e.key == 32)
      && !e.modifiers.alt && !e.modifiers.ctrl && !e.modifiers.meta) {
      if (e.action == Action::KeyDown) {
        if (!e.repeat) linkKeyDown_ = true;
        return true;
      }
      if (e.action == Action::KeyUp && std::exchange(linkKeyDown_, false)) return activate(focusedLink_);
    }
    return false;
  }

  void Element::setText(std::string s) {
    const bool oldLinks = hasInlineLinks();
    if(richText_&&context_)context_->clearInlinePointer(this);
    inlineFragments_.reset();
    richText_.reset();
    pressedLink_.reset();
    linkKeyDown_ = false;
    focusedLink_ = 0;
    text_ = std::move(s);
    invalidateLayout();
    if (oldLinks && context_) context_->focus_.refresh();
  }

  void Element::setRichText(core::RichText value) {
    if (type_ != Type::Label && !isSemanticText(type_))
      throw std::invalid_argument("Rich text requires a Label or semantic text block");
    if (value.nodes().empty()) { setText({}); return; }
    if (richText_ && *richText_ == value) return;
    detail::validateRichStyles(value);
    auto plain = value.plain();
    auto oldLinks = richText_ ? richText_->links() : std::vector<core::RichText::Link>{};
    auto links = value.links();
    pressedLink_.reset(); linkKeyDown_ = false;
    if (focusedLink_ >= oldLinks.size() || focusedLink_ >= links.size()
      || oldLinks[focusedLink_].href != links[focusedLink_].href) focusedLink_ = 0;
    if(context_)context_->clearInlinePointer(this);
    inlineFragments_.reset();
    text_ = std::move(plain);
    richText_ = std::move(value);
    invalidateLayout();
    if (context_) context_->focus_.refresh();
  }

  void Element::setFont(text::FontDescriptor f) {
    font_ = std::move(f);
    invalidateLayout();
  }

  Size Element::measureContent(Size max, text::TextLayoutEngine& engine) {
    inlineFragments_.reset();
    generatedPrefixBytes_=0;
    auto resolved=style();
    const auto& before=resolved.generatedText[0];
    const auto& after=resolved.generatedText[1];
    const bool generated=generatedInlineTextHost(type_)&&(!before.text.empty()||!after.text.empty());
    if (text_.empty()&&!generated) {
      layout_ = {};
      return {};
    }
    const auto width = max.width == unbounded ? -1 : max.width;
    if(richText_) {
      generatedPrefixBytes_=before.text.size();
      layout_=engine.layout(styledRichRuns(resolved),resolved.font,width);
    } else if(generated) {
      std::vector<core::RichText::Run> runs;
      if(!text_.empty())runs.push_back({text_,{},{}});
      layout_=engine.layout(decorateRichRuns(std::move(runs),resolved.generatedText),resolved.font,width);
    } else layout_=engine.layout(text_,resolved.font,width);
    return layout_.size;
  }
}  // namespace ladybyte::ui
