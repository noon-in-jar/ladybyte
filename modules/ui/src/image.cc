#include <ladybyte/ui/image.h>
#include <ladybyte/ui/context.h>

namespace ladybyte::ui {
  void Image::uriChanging(const std::string& value) {
    // Resolve first when attached. A failed replacement leaves the old
    // decoded source and URI intact.
    auto next = context_ ? context_->loadImage(value) : graphics::ImageResource{};
    source_ = std::move(next);
    pending_ = !context_ && !value.empty();
    invalidateLayout();
  }

  void Image::attach(Context* context) {
    const bool changed = context_ != context;
    Element::attach(context);
    if (changed && !sourceUri().empty()) {
      // A detached URI may later be mounted with a different manager.
      // Avoid resource loading while the parent's ownership is changing.
      source_.reset();
      pending_ = true;
      invalidateLayout();
    }
  }

  void Image::resolvePending() const {
    if (pending_ && context_) {
      auto next = context_->loadImage(sourceUri());
      source_ = std::move(next);
      pending_ = false;
    }
  }
}
