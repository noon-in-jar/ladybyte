#include <ladybyte/ui/image.h>
#include <ladybyte/ui/context.h>

namespace ladybyte::ui {
  void Image::uriChanging(const std::string& value) {
    if (widgetType()==Type::Picture) {
      candidates_.clear();
      source_.reset();
      pending_=true;
      invalidateLayout();
      return;
    }
    // Resolve first when attached. A failed replacement leaves the old
    // decoded source and URI intact.
    auto next = context_ ? context_->loadImage(value) : graphics::ImageResource{};
    source_ = std::move(next);
    pending_ = !context_ && !value.empty();
    invalidateLayout();
  }

  void Image::attach(Context* context) {
    const bool changed = context_ != context;
    if(changed)viewportConnection_.disconnect();
    Element::attach(context);
    if(changed && widgetType()==Type::Picture) {
      source_.reset(); candidates_.clear(); pending_=true;
      if(context)viewportConnection_=context->viewportEvents().subscribe<ViewportChanged>(
        [this](const ViewportChanged& event){refreshPicture(event.value);});
      invalidateLayout();
      return;
    }
    if (changed && !sourceUri().empty()) {
      // A detached URI may later be mounted with a different manager.
      // Avoid resource loading while the parent's ownership is changing.
      source_.reset();
      pending_ = true;
      invalidateLayout();
    }
  }

  void Image::setSources(Sources value) {
    if(widgetType()!=Type::Picture)throw std::invalid_argument("Sources require Picture");
    detail::validatePictureSources(value);
    if(sources_==value)return;
    sources_=std::move(value);
    if(context_)refreshPicture(context_->viewportMetrics());
  }

  void Image::refreshPicture(const ViewportMetrics& view) {
    if(detail::pictureCandidates(sources_,sourceUri(),view)==candidates_ && !pending_)return;
    pending_=true;
    invalidateLayout();
  }

  void Image::resolvePending() const {
    if (pending_ && context_ && widgetType()==Type::Picture) {
      auto next=detail::pictureCandidates(sources_,sourceUri(),context_->viewportMetrics());
      graphics::ImageResource image;
      for(const auto& uri:next) {
        try { image=context_->loadImage(uri); break; }
        catch(const std::runtime_error&) {} // unavailable or undecodable bundle entry
        catch(const std::invalid_argument&) {}
      }
      source_=std::move(image); candidates_=std::move(next); pending_=false;
      return;
    }
    if (pending_ && context_) {
      auto next = context_->loadImage(sourceUri());
      source_ = std::move(next);
      pending_ = false;
    }
  }
}
