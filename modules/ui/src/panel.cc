#include <ladybyte/ui/context.h>
#include <ladybyte/ui/form.h>
#include <ladybyte/ui/panel.h>
#include <ladybyte/ui/scroll_bar.h>
#include <ladybyte/ui/detail/list_marker.h>

#include <algorithm>

#include "layout.h"

namespace ladybyte::ui {
  using namespace detail;

  namespace {
    // Work in main and cross axes for both box orientations.
    struct Axes {
        Orientation orientation;

        Size operator()(Size s) const {
          return orientation == Orientation::Horizontal ? s : Size{s.height, s.width};
        }

        Insets edges(Insets p) const {
          return orientation == Orientation::Horizontal ? p
                                                        : Insets{p.top, p.left, p.bottom, p.right};
        }
    };
  }  // namespace

  Panel::Panel(Orientation o, float spacing)
    : Element(Type::Panel),
      orientation_(o),
      spacing_(spacing) {
  }

  Panel::~Panel() = default;

  ScrollBar* Panel::automaticBar(Orientation axis) {
    auto& bar = axis == Orientation::Vertical ? autoVertical_ : autoHorizontal_;
    if (!bar) {
      bar = std::make_unique<ScrollBar>(axis);
      // Overlay tracks do not cause layout feedback and keep the panel width.
      bar->setOverlay(true);
      bar->setFocusable(false);
      bar->parent_ = this;
      bar->attach(context_);
    }
    return bar.get();
  }

  void Panel::setOrientation(Orientation axis) {
    if (axis != Orientation::Vertical && axis != Orientation::Horizontal)
      throw std::invalid_argument("Invalid panel orientation");
    if (orientation_ == axis) return;
    orientation_ = axis;
    invalidateLayout();
  }

  void Panel::attach(Context* c) {
    Element::attach(c);
    if (autoHorizontal_) autoHorizontal_->attach(c);
    if (autoVertical_) autoVertical_->attach(c);
    for (auto& child : children_) {
      child->attach(c);
    }
  }

  void Panel::checkOwnership() const {
    // Managed branches have borrowed records that must be removed together.
    // Overlays have a separate root and remain independently editable.
    if (!context_ || !context_->driver_ || context_->updating_) {
      return;
    }
    const Element* root = this;
    while (root->parent_) {
      root = root->parent_;
    }
    if (root == context_->root_.get()) {
      throw std::logic_error("Change managed children through the update driver");
    }
  }

  std::vector<Element*> Panel::childElements() const {
    std::vector<Element*> result;
    for (const auto& child : children_) result.push_back(child.get());
    return result;
  }

  void Panel::checkChild(const Element* child) const {
    checkOwnership();
    if (!child || child->parent_ || child->context_) {
      throw std::invalid_argument("Expected detached child");
    }
    if (!allowsChild(type_, child->type_, children_.size()))
      throw std::invalid_argument("Invalid semantic parent/child relationship");
    if (type_ == Type::Table) {
      std::vector<Type> sequence;
      for (const auto& current : children_) sequence.push_back(current->widgetType());
      sequence.push_back(child->widgetType());
      if (!detail::validTableChildren(sequence)) throw std::invalid_argument("Invalid table child order");
    }
    detail::checkFormNesting(*this, *child);
    for (const Element* p = this; p; p = p->parent_) {
      if (p == child) {
        throw std::invalid_argument("Tree cycle");
      }
    }
  }

  Element& Panel::add(std::unique_ptr<Element>&& child) {
    checkChild(child.get());
    children_.push_back(std::move(child));
    auto& added = *children_.back();
    added.parent_ = this;
    added.attach(context_);
    if (context_ && (added.autoFocus() || dynamic_cast<Panel*>(&added) || context_->focus_.trap_)) {
      context_->focus_.refresh();
    }
    invalidateLayout();
    return added;
  }

  std::unique_ptr<Element> Panel::remove(Element& child) {
    auto it = std::ranges::find_if(children_, [&](auto& p) {
      return p.get() == &child;
    });
    if (it == children_.end()) {
      return {};
    }
    checkOwnership();
    if (context_) {
      context_->checkMutation();
      context_->dismissChildren(child, DismissReason::Detached);
      context_->focus_.forget(child);
      context_->forget(&child);
      it = std::ranges::find_if(children_, [&](auto& p) {
        return p.get() == &child;
      });
    }
    auto result = std::move(*it);
    children_.erase(it);
    child.parent_ = nullptr;
    child.attach(nullptr);
    invalidateLayout();
    return result;
  }

  void Panel::moveChild(Element& child, std::size_t index) {
    checkOwnership();
    if (context_) {
      context_->checkMutation();
    }
    if (type_ == Type::Fieldset && !children_.empty() &&
        ((child.widgetType() == Type::Legend && index != 0) ||
         (children_.front()->widgetType() == Type::Legend && child.widgetType() != Type::Legend && index == 0)))
      throw std::invalid_argument("Legend must remain the first child");
    if (type_ == Type::Details && !children_.empty() &&
        ((child.widgetType()==Type::Summary && index!=0) ||
         (children_.front()->widgetType()==Type::Summary && child.widgetType()!=Type::Summary && index==0)))
      throw std::invalid_argument("Summary must remain first");
    if (type_ == Type::Table && child.parent() == this && index < children_.size()) {
      std::vector<Type> sequence;
      for (const auto& current : children_) if (current.get() != &child) sequence.push_back(current->widgetType());
      sequence.insert(sequence.begin()+index, child.widgetType());
      if (!detail::validTableChildren(sequence)) throw std::invalid_argument("Invalid table child order");
    }
    if (!reorder(child, index)) return;
    if (context_ && context_->focus_.trap_) {
      context_->focus_.refresh();
    }
    invalidateLayout();
  }

  bool Panel::windowRoot() const {
    return context_ && context_->root_.get() == this;
  }

  Size Panel::measureContent(Size max, text::TextLayoutEngine& text) {
    if (isTableMetadata(type_)) return {};
    if (type_ == Type::Table) {
      const auto count = detail::tableColumns(static_cast<Element*>(this),
        [](auto* e){return e->widgetType();},
        [](auto* e){ if(auto* p=dynamic_cast<Panel*>(e)) return p->childElements(); return std::vector<Element*>{}; },
        [](auto* e){return e->ownVisible();}, [](auto* e){return std::size_t(e->columnSpan());});
      for (auto& child : children_) {
        if (child->type_ == Type::Tr) static_cast<Panel*>(child.get())->tableTracks_=count;
        if (isTableSection(child->type_)) for (auto* row : static_cast<Panel*>(child.get())->childElements())
          if (row->type_ == Type::Tr) static_cast<Panel*>(row)->tableTracks_=count;
      }
    }
    // Marker text is independent of the retained widget tree; numbering is
    // assigned in one pass by the parent, including visibility and reorders.
    const auto resolved = style();
    markerLayout_ = {};
    listGutter_ = type_ == Type::Dd ? 1.5f * resolved.font.size : 0.f;
    if (type_ == Type::Li && parent_ && isList(parent_->type_)) {
      const auto marker = listMarker(parent_->type_, resolved.listStyleType, markerOrdinal_);
      if (!marker.empty()) {
        auto font = resolved.font;
        font.rightToLeft = false; // punctuation stays with the ordinal
        markerLayout_ = text.layout(marker, font);
        listGutter_ = std::max(markerLayout_.size.width + font.size * .4f,
          listMarkerEms(parent_->type_, resolved.listStyleType, markerCount_) * font.size);
      }
    }
    listGutter_ = std::min(max.width, listGutter_);
    const auto reference=detail::insetReference(contentReference_,{listGutter_,0,0,0});
    auto extent = measureChildren({inner(max.width, listGutter_), max.height}, text,reference);
    extent.width += listGutter_;
    extent.height = std::max(extent.height, markerLayout_.size.height);
    if (!windowRoot() || !scrolling_) return extent;

    // Measure against the real usable width/height, not a viewport that
    // will later be narrowed by a scrollbar. Start without gutters on
    // every layout so resizing or hiding a track returns its reserved space.
    const auto viewport = context_->viewport();
    const Rect frame{0, 0, viewport.width, viewport.height};
    const auto full = contentBox(frame);
    Size measuredGutters{};
    for (int pass = 0; pass < 3; ++pass) {
      const auto required = scrollLayout(extent, full, frame, resolved).gutters;
      if (required == measuredGutters) break;
      measuredGutters = required;
      extent = measureChildren(
        {inner(max.width, listGutter_+required.width), inner(max.height, required.height)}, text,
        detail::insetReference(reference,{required.width,0,0,required.height}));
    }
    return extent;
  }

  Size Panel::measureChildren(Size max, text::TextLayoutEngine& text, SizeReference reference) {
    measuredPercentGap_.reset();
    if (type_ == Type::Tr) {
      float height=0, unit=0;
      for (auto& child:children_) {
        if (!child->locallyVisible()) continue;
        const auto margin=child->style(SizeReference{}).margin.value_or(child->box_.margin);
        const auto width=std::isfinite(max.width) ? max.width * child->columnSpan()/tableTracks_ : unbounded;
        const auto size=outer(child->measure({{},inset({width,max.height},margin)},text),margin);
        height=std::max(height,size.height);
        unit=std::max(unit,size.width/child->columnSpan());
      }
      return {std::isfinite(max.width)?max.width:unit*tableTracks_,height};
    }
    Axes axes{orientation_};
    const auto resolved=style();
    const float spacing=detail::resolvePanelGap(resolved.gap.value_or(spacing_),
      resolved.spacingPercentages.gap,reference,orientation_,resolved.spacingPercentages.gapMath);
    if(resolved.spacingPercentages.relativeGap())measuredPercentGap_=spacing;
    auto heading = Element::measureContent(max, text);
    Size total{};
    bool first = true;
    auto appendSize=[&](Size size) {
      size=axes(size);
      total.width+=size.width+(first?0:spacing);
      total.height=std::max(total.height,size.height);
      first=false;
    };
    auto measureGenerated=[&](std::size_t index) {
      auto& box=generatedBoxes_[index];
      const auto& spec=resolved.generatedText[index];
      box={};
      if(!generatedContainerHost(type_)||!spec.present)return;
      box.present=true;
      box.limits=spec.resolvedLimits(reference);
      box.padding=spec.resolvedPadding(reference);
      auto innerSize=inset(constrain(max,box.limits),box.padding);
      if(!spec.text.empty())box.layout=text.layout(spec.text,resolved.font,
        innerSize.width==unbounded?-1:innerSize.width);
      box.desired=constrain(constrain(outer(box.layout.size,box.padding),box.limits),{{},max});
      appendSize(box.desired);
    };
    measureGenerated(0);
    const auto count = isList(type_) ? std::ranges::count_if(children_, [](const auto& c) {
      return c->locallyVisible() && c->type_ == Type::Li;
    }) : 0;
    std::size_t ordinal = 0;
    for (auto& child : children_) {
      if (!child->locallyVisible() || isTableMetadata(child->type_) || dynamic_cast<Portal*>(child.get())) {
        continue;
      }
      if (isList(type_) && child->type_ == Type::Li) {
        if (auto* item = dynamic_cast<Panel*>(child.get())) {
          item->markerOrdinal_ = ++ordinal;
          item->markerCount_ = static_cast<std::size_t>(count);
        }
      }
      const auto childStyle=child->style(reference);
      auto margin = childStyle.margin.value_or(child->box_.margin);
      SizeReference assigned;
      if(childStyle.alignSelf.value_or(child->box_.align)==Align::Stretch) {
        const auto available=detail::insetReference(reference,margin);
        if(orientation_==Orientation::Vertical)assigned.width=available.width;
        else if(available.height)assigned.height=std::max(0.f,*available.height-heading.height);
      }
      auto size = outer(child->measure({{}, inset(max, margin)}, text,reference,assigned), margin);
      if (dynamic_cast<ScrollBar*>(child.get())) {
        continue;
      }
      appendSize(size);
    }
    measureGenerated(1);
    auto body = axes(total);
    return {std::max(body.width, heading.width), body.height + heading.height};
  }

  Rect Panel::content() const {
    auto view = Element::content();
    view.width = inner(view.width, gutters_.width);
    view.height = inner(view.height, gutters_.height);
    const auto leading = std::min(view.width, listGutter_);
    if (style().direction != Direction::RightToLeft) view.x += leading;
    view.width = inner(view.width, leading);
    return view;
  }

  Panel::ScrollLayout Panel::scrollLayout(Size extent,
    Rect full, Rect trackArea, const Style& resolved) const {
    ScrollLayout result;
    bool manualVertical = false, manualHorizontal = false;
    for (auto& child : children_) {
      if (auto* bar = dynamic_cast<ScrollBar*>(child.get())) {
        const bool v = bar->orientation() == Orientation::Vertical;
        (v ? manualVertical : manualHorizontal) = true;
        if (bar->locallyVisible()) (v ? result.vertical : result.horizontal) = bar;
      }
    }
    if (!scrolling_ || resolved.scrollbarWidth == ScrollbarWidth::None) return result;
    const float thickness = resolved.scrollbarSize > 0 ? resolved.scrollbarSize
      : resolved.scrollbarWidth == ScrollbarWidth::Thin ? 6.f : 12.f;
    const bool reserveAutomatic = windowRoot();

    // Reserving one axis can cause overflow on the other. The same geometry
    // is used during measurement and arrangement; no widgets are created here.
    for (int pass = 0; pass < 2; ++pass) {
      if (scrollsVertically() && (result.vertical || !manualVertical)
        && extent.height > inner(full.height, result.gutters.height)) {
        result.width = result.vertical
          ? std::min(full.width, result.vertical->desired().width)
          : std::min(trackArea.width, thickness);
        if (result.vertical ? !result.vertical->overlay() : reserveAutomatic)
          result.gutters.width = result.width;
      }
      if (scrollsHorizontally() && (result.horizontal || !manualHorizontal)
        && extent.width > inner(full.width, result.gutters.width)) {
        result.height = result.horizontal
          ? std::min(full.height, result.horizontal->desired().height)
          : std::min(trackArea.height, thickness);
        if (result.horizontal ? !result.horizontal->overlay() : reserveAutomatic)
          result.gutters.height = result.height;
      }
    }
    return result;
  }

  void Panel::arrange(Rect r) {
    bounds_ = r;
    if (isTableMetadata(type_)) { Element::arrange({}); return; }
    for (auto& child : children_) {
      if (auto* bar = dynamic_cast<ScrollBar*>(child.get())) bar->arrange({});
    }
    if (autoVertical_) autoVertical_->arrange({});
    if (autoHorizontal_) autoHorizontal_->arrange({});
    const auto full = Element::content();
    // Window tracks belong to the safe client viewport, not to the root's
    // CSS padding/border. Nested overlay tracks sit at their own inner border.
    const Rect overlayArea = windowRoot() ? r : paddingBox();
    auto tracks = scrollLayout(extent_, full, overlayArea, style());
    gutters_ = tracks.gutters;
    auto* vertical = tracks.vertical;
    auto* horizontal = tracks.horizontal;
    const float width = tracks.width, height = tracks.height;
    if (width > 0 && !vertical) vertical = automaticBar(Orientation::Vertical);
    if (height > 0 && !horizontal) horizontal = automaticBar(Orientation::Horizontal);
    Rect vTrack{}, hTrack{};
    if (width > 0) {
      const auto area = vertical == autoVertical_.get() ? overlayArea : full;
      vTrack = {area.x + area.width - width, area.y, width, area.height};
    }
    if (height > 0) {
      const auto area = horizontal == autoHorizontal_.get() ? overlayArea : full;
      hTrack = {area.x, area.y + area.height - height, area.width, height};
    }
    // Reserve the shared corner only if tracks actually intersect. Mixed
    // automatic/manual tracks may be in different rectangles.
    if (!vTrack.empty() && !hTrack.empty()
      && vTrack.x < hTrack.x + hTrack.width && hTrack.x < vTrack.x + vTrack.width
      && vTrack.y < hTrack.y + hTrack.height && hTrack.y < vTrack.y + vTrack.height) {
      vTrack.height = std::max(0.f, hTrack.y - vTrack.y);
      hTrack.width = std::max(0.f, vTrack.x - hTrack.x);
    }
    if (width > 0) vertical->arrange(vTrack);
    if (height > 0) horizontal->arrange(hTrack);
    Element::arrange(r);
    if (listGutter_ > 0) {
      limit_.x = inner(limit_.x, listGutter_);
      scroll_.x = std::min(scroll_.x, limit_.x);
    }
    if (type_ == Type::Tr) {
      const auto area=content();
      const bool rtl=style().direction==Direction::RightToLeft;
      std::size_t first=0;
      for (auto& child:children_) {
        if (!child->locallyVisible()) continue;
        const auto span=std::size_t(child->columnSpan());
        const auto track=detail::tableTrack(area.width+limit_.x,tableTracks_,first,span,rtl);
        const auto m=child->arrangedBox_.margin;
        child->arrange({area.x-scroll_.x+track.x+m.left,area.y-scroll_.y+m.top,
          inner(track.width,m.left+m.right),inner(area.height+limit_.y,m.top+m.bottom)});
        first+=span;
      }
      return;
    }
    Axes axes{orientation_};
    const auto resolved = style();
    const bool rtl = resolved.direction == Direction::RightToLeft;
    const float spacing=resolved.spacingPercentages.relativeGap()?measuredPercentGap_.value_or(0.f):resolved.gap.value_or(spacing_);
    auto [x, y, w, h] = content();
    x -= scroll_.x;
    y += layout_.size.height - scroll_.y;
    auto available = axes({w + limit_.x, inner(h + limit_.y, layout_.size.height)});
    float remaining = available.width;
    int expand = 0, count = 0;
    for(const auto& box:generatedBoxes_)if(box.present) {
      remaining-=axes(box.desired).width;
      if(count++)remaining-=spacing;
    }
    for (auto& child : children_) {
      if (!child->locallyVisible() || isTableMetadata(child->type_) || dynamic_cast<Portal*>(child.get()) || dynamic_cast<ScrollBar*>(child.get())) {
        continue;
      }
      remaining -= axes(outer(child->desired_, child->arrangedBox_.margin)).width;
      if (count++) {
        remaining -= spacing;
      }
      if (child->arrangedBox_.expand) {
        ++expand;
      }
    }
    float cursor = 0;
    auto arrangeOne=[&](Box box,Size desired) {
      // Mirror the horizontal axis, not the logical children or physical margins.
      if (rtl) std::swap(box.margin.left, box.margin.right);
      auto margin = axes.edges(box.margin);
      auto size = axes(desired);
      auto maximum = axes(box.limits.max);
      if (box.expand) {
        float extra =
          std::min(std::max(0.f, remaining) / expand, std::max(0.f, maximum.width - size.width));
        size.width += extra;
        remaining -= extra;
        --expand;
      }
      float cross = inner(available.height, margin.top + margin.bottom);
      if (box.align == Align::Stretch) {
        size.height = std::min(maximum.height, cross);
      }
      float gap = cross - size.height;
      float offset = box.align == Align::Center ? gap / 2 : box.align == Align::End ? gap : 0;
      cursor += margin.left;
      auto pos = axes({cursor, margin.top + offset});
      auto physical = axes(size);
      if (rtl) pos.width = w + limit_.x - pos.width - physical.width;
      Rect frame{x+pos.width,y+pos.height,physical.width,physical.height};
      cursor += size.width + margin.right + spacing;
      return frame;
    };
    auto arrangeGenerated=[&](std::size_t index) {
      auto& box=generatedBoxes_[index];
      if(!box.present)return;
      Box limits;
      limits.limits=box.limits;
      box.bounds=arrangeOne(limits,box.desired);
      box.layout=box.layout.aligned(inner(box.bounds.width,box.padding.left+box.padding.right));
    };
    arrangeGenerated(0);
    for(auto& child:children_) {
      if(!child->locallyVisible()||isTableMetadata(child->type_)||dynamic_cast<Portal*>(child.get())||dynamic_cast<ScrollBar*>(child.get()))continue;
      child->arrange(arrangeOne(child->arrangedBox_,child->desired_));
    }
    arrangeGenerated(1);
  }

  void Panel::paint(graphics::Canvas& c) const {
    if (isTableMetadata(type_)) return;
    Element::paint(c);
    if (!markerLayout_.runs.empty() && listGutter_ > 0) {
      const auto resolved = style();
      auto box = Element::content();
      const auto gap = resolved.font.size * .3f;
      const auto x = resolved.direction == Direction::RightToLeft
        ? box.x + box.width - listGutter_ + gap
        : box.x + listGutter_ - markerLayout_.size.width - gap;
      c.save();
      c.clipRect(box);
      c.drawText(markerLayout_, {x, box.y}, resolved.markerColor.value_or(resolved.foreground));
      c.restore();
    }
    c.save();
    c.clipRect(content());
    const auto resolved=style();
    auto paintGenerated=[&](std::size_t index) {
      const auto& box=generatedBoxes_[index];
      if(!box.present||box.bounds.empty())return;
      const auto& spec=resolved.generatedText[index];
      if(spec.background) {
        if(spec.cornerShape)paintCornerBackground(c,box.bounds,*spec.cornerShape,*spec.background);
        else c.drawRoundedRect(box.bounds,spec.radius,{*spec.background});
      }
      const auto& padding=box.padding;
      const Rect innerBox{box.bounds.x+padding.left,box.bounds.y+padding.top,
        inner(box.bounds.width,padding.left+padding.right),inner(box.bounds.height,padding.top+padding.bottom)};
      c.save();c.clipRect(innerBox);
      c.drawText(box.layout,{innerBox.x,innerBox.y+inner(innerBox.height,box.layout.size.height)/2},
        spec.color.value_or(resolved.foreground));
      c.restore();
    };
    paintGenerated(0);
    for (auto& child : children_) {
      if (child->locallyVisible() && !isTableMetadata(child->type_) && !dynamic_cast<Portal*>(child.get()) && !dynamic_cast<ScrollBar*>(child.get())) {
        child->paint(c);
      }
    }
    paintGenerated(1);
    c.restore();
    for (auto& child : children_) {
      if (child->locallyVisible() && dynamic_cast<ScrollBar*>(child.get())) child->paint(c);
    }
    if (autoHorizontal_) autoHorizontal_->paint(c);
    if (autoVertical_) autoVertical_->paint(c);
  }

  Element* Panel::cssHit(Vec2 p) {
    if(!effectivelyVisible())return nullptr;
    // Private automatic scrollbars belong to the authored panel, not its children.
    if(autoVertical_&&autoVertical_->cssHit(p))return this;
    if(autoHorizontal_&&autoHorizontal_->cssHit(p))return this;
    for(auto& child:children_)
      if(dynamic_cast<ScrollBar*>(child.get()))
        if(auto* target=child->cssHit(p))return target;
    if(content().contains(p))
      for(auto it=children_.rbegin();it!=children_.rend();++it) {
        if(!(*it)->locallyVisible()||isTableMetadata((*it)->type_)||dynamic_cast<Portal*>(it->get())||dynamic_cast<ScrollBar*>(it->get()))continue;
        if(auto* target=(*it)->cssHit(p))return target;
      }
    return Element::cssHit(p);
  }

  Element* Panel::hit(Vec2 p) {
    if (visible_ && enabled_) {
      if (autoVertical_) if (auto* target = autoVertical_->hit(p)) return target;
      if (autoHorizontal_) if (auto* target = autoHorizontal_->hit(p)) return target;
      for (auto& child : children_) {
        if (auto* bar = dynamic_cast<ScrollBar*>(child.get())) {
          if (auto* target = bar->hit(p)) return target;
        }
      }
    }
    if (!visible_ || !enabled_ || !content().contains(p)) {
      return Element::hit(p);
    }
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
      if (!(*it)->locallyVisible() || isTableMetadata((*it)->type_) || dynamic_cast<Portal*>(it->get())) continue;
      if (auto* target = (*it)->hit(p)) {
        return target;
      }
    }
    return Element::hit(p);
  }
}  // namespace ladybyte::ui
