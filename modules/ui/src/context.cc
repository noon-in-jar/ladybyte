#include "forced_palette_access.h"
#include <ladybyte/ui/image_model.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/popup.h>
#include <ladybyte/ui/navigation.h>
#include <ladybyte/ui/tooltip.h>

#include <algorithm>

namespace ladybyte::ui {
  void Context::setDirection(Direction value) {
    if (direction_ == value) return;
    direction_ = value;
    layoutDirty_ = paintDirty_ = true;
  }
  void Context::setLanguage(std::string value) {
    if (language_ == value) return;
    language_ = std::move(value);
    layoutDirty_ = paintDirty_ = true;
  }
  namespace {
    // Keep borrowed nodes alive during layout, drawing and cancellation callbacks.
    struct PresentationGuard {
        bool& flag;
        bool previous;

        explicit PresentationGuard(bool& value)
          : flag(value),
            previous(std::exchange(value, true)) {
        }

        ~PresentationGuard() {
          flag = previous;
        }
    };
  }  // namespace

  void Context::checkMutation() const {
    if (dispatching_ || presenting_ || focus_.busy_ || core::EventDispatcher::dispatching()) {
      throw std::logic_error("Defer removal until input dispatch returns");
    }
  }

  void Context::forget(Element* subtree) {
    PresentationGuard guard(presenting_);
    for(auto slot:{&cssHover_,&cssActive_})
      for(auto* p=*slot;p;p=p->parent_)
        if(p==subtree) {setCssPointer(*slot,nullptr);break;}
    for (auto slot : {&hover_, &capture_}) {
      for (auto* p = *slot; p; p = p->parent_) {
        if (p == subtree) {
          auto* lost = std::exchange(*slot, nullptr);
          if (lost != capture_) {
            lost->onEvent(Input{Action::Cancel});
          }
          Tooltip::update(lost, true, false, true);
          break;
        }
      }
    }
  }

  void Context::setDriver(std::unique_ptr<UpdateDriver> driver) {
    if (driver_ || root_ || updating_) {
      throw std::logic_error("UI root already managed");
    }
    driver_ = std::move(driver);
  }

  void Context::update() {
    if (updating_ || dispatching_ || presenting_ || focus_.busy_
      || core::EventDispatcher::dispatching()) {
      return;
    }
    if (closing_) {
      closeOverlay();
    }
    if (!driver_) {
      return;
    }
    updating_ = true;
    try {
      driver_->update();
    } catch (...) {
      updating_ = false;
      throw;
    }
    updating_ = false;
    focus_.run();
  }

  void Context::setRoot(std::unique_ptr<Element> root) {
    checkMutation();
    if (root && requiresDocumentParent(root->type_)) throw std::invalid_argument("This semantic element requires a document parent");
    if (!updating_) {
      driver_.reset();
    }
    closeOverlay();
    if (root_) {
      dismissChildren(*root_, DismissReason::Detached);
      focus_.forget(*root_);
    }
    hover_ = capture_ = cssHover_ = cssActive_ = nullptr;
    cssHoverInline_=cssActiveInline_=0;
    root_ = std::move(root);
    if (root_) {
      root_->attach(this);
      focus_.refresh();
    }
    layoutDirty_ = paintDirty_ = true;
  }

  graphics::ImageResource Context::loadImage(const std::string& uri) const {
    detail::validateImageUri(uri);
    if (uri.empty()) return {};
    if (!imageLoader_) throw std::logic_error("Install an image loader before loading " + uri);
    auto image = imageLoader_(uri);
    if (!image) throw std::runtime_error("Unknown image " + uri);
    return image;
  }

  void Context::setTheme(Theme theme) {
    theme_ = std::move(theme);
    activeTheme_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setTheme(std::shared_ptr<const Theme> theme) {
    Theme next;
    if (theme) {
      auto tokens = theme->tokens(hostDark_);
      next = tokens ? Theme::fromTokens(*tokens) : *theme;
    }
    theme_ = std::move(next);
    activeTheme_ = std::move(theme);
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHostDark(bool dark) {
    if (hostDark_ == dark) return;
    hostDark_ = dark;
    propertyRegistry_.reset();
    if (activeTheme_) setTheme(activeTheme_);
    else layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHostReducedMotion(std::optional<bool> reduce) {
    if (hostReducedMotion_ == reduce) return;
    hostReducedMotion_ = reduce;
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHostInputCapabilities(css::MediaInputCapabilities input) {
    if (hostInputCapabilities_ == input) return;
    hostInputCapabilities_ = input;
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHostAccessibilityPreferences(css::MediaAccessibilityPreferences preferences) {
    if (hostAccessibilityPreferences_ == preferences) return;
    hostAccessibilityPreferences_ = preferences;
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
  }

  void Context::setHostOutputCapabilities(css::MediaOutputCapabilities output) {
    if(hostOutputCapabilities_==output)return;
    hostOutputCapabilities_=output;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setRendererColorCapabilities(css::MediaColorCapabilities renderer) {
    if(rendererColorCapabilities_==renderer)return;
    rendererColorCapabilities_=renderer;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setVideoColorCapabilities(css::MediaVideoCapabilities video) {
    if(videoColorCapabilities_==video)return;
    videoColorCapabilities_=video;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostDisplayMode(std::optional<css::MediaDisplayMode> mode) {
    if(hostDisplayMode_==mode)return;
    hostDisplayMode_=mode;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostUpdateCapability(std::optional<css::MediaUpdate> capability) {
    if(hostUpdateCapability_==capability)return;
    hostUpdateCapability_=capability;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostOverflowCapabilities(css::MediaOverflowCapabilities capability) {
    if(hostOverflowCapabilities_==capability)return;
    hostOverflowCapabilities_=capability;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostInvertedColors(std::optional<bool> inverted) {
    if(hostInvertedColors_==inverted)return;
    hostInvertedColors_=inverted;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostEnvironmentBlending(std::optional<css::MediaEnvironmentBlending> mode) {
    if(hostEnvironmentBlending_==mode)return;
    hostEnvironmentBlending_=mode;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostNavControls(std::optional<css::MediaNavControls> controls) {
    if(hostNavControls_==controls)return;
    hostNavControls_=controls;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostScripting(std::optional<css::MediaScripting> scripting) {
    if(hostScripting_==scripting)return;
    hostScripting_=scripting;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostViewportSegments(css::MediaViewportSegments segments) {
    if(segments.horizontal==0)segments.horizontal.reset();
    if(segments.vertical==0)segments.vertical.reset();
    if(hostViewportSegments_==segments)return;
    hostViewportSegments_=segments;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostDisplayCharacteristics(css::MediaDisplayCharacteristics characteristics) {
    if(hostDisplayCharacteristics_==characteristics)return;
    hostDisplayCharacteristics_=characteristics;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::setHostReducedData(std::optional<bool> reduce) {
    if(hostReducedData_==reduce)return;
    hostReducedData_=reduce;
    propertyRegistry_.reset();
    layoutDirty_=paintDirty_=true;
  }

  void Context::resize(Size size) {
    setViewportMetrics({size, {}});
  }

  void Context::setViewportMetrics(ViewportMetrics metrics) {
    metrics = detail::normalizeViewport(metrics);
    if (viewportState_.get() == metrics) return;
    size_ = metrics.contentSize();
    propertyRegistry_.reset();
    layoutDirty_ = paintDirty_ = true;
    viewportState_.set(metrics);
  }

  void Context::layout() {
    if (presenting_) {
      return;
    }
    if (closing_ && !focus_.busy_ && !dispatching_) {
      closeOverlay();
    }
    if (!layoutDirty_) {
      focus_.reveal();
    }
    if (!layoutDirty_) {
      return;
    }

    PresentationGuard guard(presenting_);
    // Focus reveal and dismissal callbacks can invalidate geometry. Bound
    // conflicting listeners instead of recursively exhausting the stack.
    for (int pass = 0; pass < 32; ++pass) {
      if (root_ && root_->visible_ && !dynamic_cast<Portal*>(root_.get())) {
        root_->measure({size_, size_}, text_,{size_.width,size_.height});
        root_->arrange({0, 0, size_.width, size_.height});
      }
      layoutDirty_ = false;
      try {
        layoutOverlays();
      } catch (...) {
        layoutDirty_ = true;
        throw;
      }
      focus_.reveal();
      // Re-evaluate the stationary pointer after external geometry/tree changes.
      // Latch the result for this layout transaction; a :hover rule that moves
      // its own box must not produce an unbounded hover/layout feedback loop.
      if(pass==0) {
        if(pointerInside_) {
          auto* target=cssPointerHit(pointerPosition_);
          const auto ordinal=target?target->inlineNodeAt(pointerPosition_):0;
          setCssPointer(cssHover_,target,ordinal);
        }
        if(cssActive_) {
          bool allowed=cssActive_->effectivelyVisible();
          Portal* blocking=nullptr;
          for(auto* layer:layers_)if(layer->modal()&&layer->acceptsInput())blocking=layer;
          bool inBlocking=!blocking,inOverlay=!overlay_;
          for(auto* p=cssActive_;p;p=p->parent_) {
            inBlocking|=p==blocking;
            inOverlay|=p==overlay_.get();
            if(auto* layer=dynamic_cast<Portal*>(p))allowed&=layer->acceptsPointer();
          }
          allowed&=inBlocking&&(blocking||inOverlay);
          if(!allowed)setCssPointer(cssActive_,nullptr);
        }
      }
      if (!layoutDirty_) {
        return;
      }
    }
    throw std::logic_error("Overlay layout did not converge");
  }

  void Context::paint(graphics::Canvas& canvas) {
    if (presenting_) {
      throw std::logic_error("Recursive overlay presentation");
    }
    layout();
    progressFrame_=AnimationClock::time_point::max();
    PresentationGuard guard(presenting_);
    const auto metrics = viewportMetrics();
    const auto& insets = metrics.safeArea;
    const bool inset = insets != Insets{};
    const bool visibleRoot = root_ && root_->visible_ && !dynamic_cast<Portal*>(root_.get());
    // The automatic forced canvas covers the entire drawable, including
    // transparent root backgrounds, explicit smaller roots and safe areas.
    // An opted-out root retains the original renderer clear and author paint.
    if(auto palette=detail::ForcedPaletteAccess::palette(this);
        palette&&(!root_||root_->style().forcedColorAdjust==detail::ForcedColorAdjust::Auto))
      canvas.drawRect({0,0,metrics.size.width,metrics.size.height},
        {*palette->get(detail::SystemColor::Canvas)});
    if (inset) {
      // Extend the root's surface color, not interactive content, into the
      // four nonoverlapping unsafe strips. The drawable stays full-size.
      if (visibleRoot) {
        const auto color = root_->style().background;
        const float width = metrics.size.width, height = metrics.size.height;
        canvas.drawRect({0, 0, width, insets.top}, {color});
        canvas.drawRect({0, height - insets.bottom, width, insets.bottom}, {color});
        canvas.drawRect({0, insets.top, insets.left, size_.height}, {color});
        canvas.drawRect({width - insets.right, insets.top, insets.right, size_.height}, {color});
      }
      canvas.save();
      canvas.translate({insets.left, insets.top});
      canvas.clipRect({0, 0, size_.width, size_.height});
    }
    if (visibleRoot) {
      root_->paint(canvas);
    }
    for (auto* layer : layers_) {
      if (layer->modal()) {
        // A modal backdrop covers the drawable viewport, including the
        // safe-area strips. Restore the caller transform just for this
        // paint, then resume the logical safe-area clip for the dialog.
        if(inset)canvas.restore();
        canvas.drawRect({0,0,metrics.size.width,metrics.size.height},
          {layer->style().backdropColor.value_or(Color{0,0,0,90})});
        if(inset) {
          canvas.save();canvas.translate({insets.left,insets.top});
          canvas.clipRect({0,0,size_.width,size_.height});
        }
      }
      if (layer->presentation_) {
        canvas.save();
        layer->presentation_(*layer, canvas);
        canvas.restore();
      } else {
        layer->paint(canvas);
      }
    }
    if (inset) canvas.restore();
    paintDirty_ = layoutDirty_ || closing_;
  }

  void Context::change(Element*& slot, Element* target, Action leave, Action enter) {
    if (slot == target) {
      return;
    }
    auto* previous = std::exchange(slot, target);
    if (&slot == &hover_) {
      Tooltip::update(previous, true, false);
      Tooltip::update(target, true, true);
    }
    invalidatePaint();
    if (previous) {
      previous->deliver(Input{leave});
    }
    if (slot) {
      slot->deliver(Input{enter});
    }
  }

  Element* Context::cssPointerHit(Vec2 position) {
    if(!Rect{0,0,size_.width,size_.height}.contains(position))return nullptr;
    for(auto it=layers_.rbegin();it!=layers_.rend();++it) {
      auto* layer=*it;
      if(!layer->acceptsPointer())continue;
      if(auto* target=static_cast<Element*>(layer)->cssHit(position))return target;
      if(layer->modal()||layer==overlay_.get())return nullptr;
    }
    return !overlay_&&root_&&!dynamic_cast<Portal*>(root_.get())?root_->cssHit(position):nullptr;
  }

  bool Context::cssPointerWithin(const Element* element,const Element* target) const {
    // A native portal is a presentation top layer: designation stops there.
    for(auto* p=target;p;p=p->parent_) {
      if(p==element)return true;
      if(dynamic_cast<const Portal*>(p))break;
    }
    return false;
  }

  void Context::setCssPointer(Element*& slot,Element* target,std::size_t inlineOrdinal) {
    auto& ordinal=&slot==&cssHover_?cssHoverInline_:cssActiveInline_;
    if(!target)inlineOrdinal=0;
    if(slot==target&&ordinal==inlineOrdinal)return;
    ordinal=inlineOrdinal;
    const auto* previous=std::exchange(slot,target);
    if(pointerAffectsStyle(previous,target))layoutDirty_=paintDirty_=true;
  }

  void Context::clearInlinePointer(Element* owner) {
    if(cssHover_==owner)setCssPointer(cssHover_,owner);
    if(cssActive_==owner)setCssPointer(cssActive_,owner);
  }

  bool Context::shortcut(Element* node, const Input& e) {
    if (!node || !node->locallyVisible() || !node->enabled_) {
      return false;
    }
    if (auto* portal = dynamic_cast<Portal*>(node); portal && !portal->acceptsInput()) {
      return false;
    }
    if (node->shortcut(e)) {
      return true;
    }
    if (auto* panel = dynamic_cast<Panel*>(node)) {
      for (auto& child : panel->children_) {
        if (shortcut(child.get(), e)) {
          return true;
        }
      }
    }
    return false;
  }

  bool Context::handleNativeBack() {
    update(); // Apply pending modal/navigation state before routing this request.
    // Existing Escape routing gives the topmost popup/modal, focused control
    // and navigation shortcuts first refusal. A vetoed navigation still
    // consumes Back; it must never fall through to application exit.
    if (dispatchEvent(Input{Action::KeyDown, {}, 27})) return true;

    auto navigate = [](const std::shared_ptr<NavigationController>& controller) {
      if (!controller || !controller->enabled || !controller->canGoBack()) return false;
      controller->back();
      return true;
    };
    for (auto* element = focus_.focused(); element; element = element->parent()) {
      if (dynamic_cast<NavigationRegion*>(element)
          && navigate(NavigationRegion::resolve(*element))) return true;
    }

    // With no focus in a navigation outlet (common on touch screens), a
    // single visible controller can still own the Back action. Do not select
    // an arbitrary one if multiple unrelated scopes are active.
    std::shared_ptr<NavigationController> candidate;
    bool ambiguous = false;
    auto visit = [&](auto&& self, Element* element) -> void {
      if (!element || !element->locallyVisible() || !element->ownEnabled()) return;
      if (dynamic_cast<NavigationRegion*>(element)) {
        auto controller = NavigationRegion::resolve(*element);
        if (controller && controller->enabled && controller->canGoBack()) {
          if (candidate && candidate != controller) ambiguous = true;
          candidate = std::move(controller);
        }
      }
      if (auto* panel = dynamic_cast<Panel*>(element))
        for (auto* child : panel->childElements()) self(self, child);
    };
    visit(visit, root_.get());
    return !ambiguous && navigate(candidate);
  }

  bool Context::dispatchEvent(const Input& e) {
    if (dispatching_ || presenting_ || focus_.busy_) {
      throw std::logic_error("Recursive UI input");
    }
    if (closing_) {
      closeOverlay();
    }
    dispatching_ = true;
    bool handled;
    try {
      handled = routeInput(e);
    } catch (...) {
      dispatching_ = false;
      throw;
    }
    dispatching_ = false;
    if (closing_) {
      closeOverlay();
    }
    return handled;
  }

  bool Context::routeInput(const Input& e, bool forwarded) {
    layout();
    if (e.action == Action::Cancel || e.action == Action::Leave) {
      pointerInside_=false;
      setCssPointer(cssHover_,nullptr);
      if(e.action==Action::Cancel)setCssPointer(cssActive_,nullptr);
      change(hover_, nullptr, Action::Leave, Action::Enter);
      if (e.action == Action::Cancel) {
        change(capture_, nullptr, Action::Cancel, Action::Down);
        focus_.clearFocus(FocusReason::Invalidated);
      }
      return false;
    }
    Portal* blocking = nullptr;
    for (auto* layer : layers_) {
      if (layer->modal() && layer->acceptsInput()) {
        blocking = layer;
      }
    }
    bool modal = blocking != nullptr;
    if (capture_) {
      bool allowed = !blocking;
      for (auto* p = capture_; p; p = p->parent()) {
        auto* layer = dynamic_cast<Portal*>(p);
        if (!layer) {
          continue;
        }
        allowed = layer->acceptsPointer();
        if (allowed && blocking) {
          auto* ancestor = p;
          while (ancestor && ancestor != blocking) {
            ancestor = ancestor->parent();
          }
          allowed = ancestor != nullptr;
        }
        break;
      }
      if (!allowed) {
        change(capture_, nullptr, Action::Cancel, Action::Down);
      }
    }
    if (e.action == Action::KeyDown && e.key == 27) {
      for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
        auto* layer = *it;
        if (!layer->acceptsInput()) {
          continue;
        }
        if (layer == overlay_.get()) {
          if (auto* focused = focus_.focused(); focused && focused->deliver(e)) {
            return true;
          }
          closeOverlay();
          return true;
        }
        if (auto* popup = dynamic_cast<Popup*>(layer)) {
          if (popup->escape_) {
            popup->dismiss(DismissReason::Escape);
            return true;
          }
          break;
        }
        if (layer == blocking) {
          break;
        }
      }
    }
    if (e.action == Action::KeyDown
      && (modal ? shortcut(blocking, e) : shortcut(overlay_.get(), e) || shortcut(root_.get(), e))) {
      return true;
    }
    Element* target = focus_.focused();
    if (e.action == Action::Wheel || e.action == Action::Move || e.action == Action::Down
      || e.action == Action::Up) {
      pointerPosition_=e.position;
      pointerInside_=!e.touchPointer&&Rect{0,0,size_.width,size_.height}.contains(e.position);
      auto* cssHit=cssPointerHit(e.position);
      const auto ordinal=cssHit?cssHit->inlineNodeAt(e.position):0;
      setCssPointer(cssHover_,pointerInside_?cssHit:nullptr,ordinal);
      if(e.action==Action::Down)setCssPointer(cssActive_,cssHit,ordinal);
      else if(e.action==Action::Up)setCssPointer(cssActive_,nullptr);
      Element* hit = nullptr;
      for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
        auto* layer = *it;
        if (!layer->acceptsPointer()) {
          continue;
        }
        hit = static_cast<Element*>(layer)->hit(e.position);
        if (hit) {
          break;
        }
        if (e.action == Action::Down) {
          if (auto* popup = dynamic_cast<Popup*>(layer); popup && popup->outside_) {
            bool forward = popup->forward_ && !popup->modal();
            popup->dismiss(DismissReason::OutsidePress);
            if (forward && !forwarded && !popup->isOpen() && !closing_) {
              return routeInput(e, true);
            }
            return true;
          }
          if (layer == overlay_.get() && !modal) {
            closeOverlay();
            return true;
          }
        }
        if (layer == blocking || layer == overlay_.get()) {
          break;
        }
      }
      if (!hit && !modal && !overlay_ && root_ && !dynamic_cast<Portal*>(root_.get())) {
        hit = root_->hit(e.position);
      }
      change(hover_, hit, Action::Leave, Action::Enter);
      if (e.action == Action::Down) {
        Tooltip::update(hover_, true, false, true);
        Tooltip::update(focus_.focused(), false, false, true);
        capture_ = hover_;
        auto* candidate = hover_;
        while (candidate && !candidate->focusable()) {
          candidate = candidate->parent_;
        }
        if (candidate) {
          focus_.requestFocus(*candidate, FocusReason::Pointer);
        } else if (!focus_.trap_) {
          focus_.clearFocus(FocusReason::Pointer);
        }
        invalidatePaint();
      }
      target = capture_ && e.action != Action::Wheel ? capture_ : hover_;
      if (e.action == Action::Up) {
        target = std::exchange(capture_, nullptr);
        if (target) {
          invalidatePaint();
        }
      }
    }
    for (auto* p = target; p; p = p->parent_) {
      if (p->deliver(e) || closing_) {
        return true;
      }
      if (p == blocking) break;
    }
    return focus_.navigate(e) || modal;
  }
}  // namespace ladybyte::ui
