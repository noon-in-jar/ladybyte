#pragma once
#include <ladybyte/ui/element.h>

#include <algorithm>

namespace ladybyte::ui {
  /// Use intrinsic units, distort to fill, fit entirely, or crop to fill.
  enum class ImageFit {
    Natural,
    Stretch,
    Contain,
    Cover
  };

  /// Present a shared decoded raster. Empty resources and invalid crops leave the frame empty.
  class Image final : public Element {
    public:
      /// Create an empty, noninteractive image.
      Image()
        : Element(Type::Image) {
      }

      /// Retain the supplied resource. Pass null to clear.
      void setSource(graphics::ImageResource value) {
        source_ = std::move(value);
        invalidateLayout();
      }

      /// Select source pixels, or nullopt for the full raster.
      void setSourceRect(std::optional<core::Rect<int>> value) {
        crop_ = value;
        invalidateLayout();
      }

      /// Set the destination scaling policy.
      void setFit(ImageFit value) {
        fit_ = value;
        invalidatePaint();
      }

      /// Fraction of unused space before the image on each axis.
      void setAlignment(Vec2 value) {
        alignment_ = value;
        invalidatePaint();
      }

      /// Set drawing opacity from zero to one.
      void setOpacity(float value) {
        opacity_ = value;
        invalidatePaint();
      }

      /// Choose pixel sampling.
      void setFilter(graphics::Filter value) {
        filter_ = value;
        invalidatePaint();
      }

      /// Images allow underlying controls to handle input.
      bool interactive() const override {
        return false;
      }

      /// Logical size of the selected source pixels.
      Size intrinsicSize() const {
        if (!source_) {
          return {};
        }
        auto size = source_->size();
        auto [x, y, w, h] = pixels();
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x > size.width - w || y > size.height - h) {
          return {};
        }
        return {w / source_->density(), h / source_->density()};
      }

      /// Paint inside the padded box, clipping oversized content.
      void paint(graphics::Canvas& recorder) const override {
        paintFrame(recorder);
        auto view = content();
        auto [w, h] = intrinsicSize();
        if (view.empty() || w <= 0 || h <= 0) {
          return;
        }
        if (fit_ == ImageFit::Stretch) {
          w = view.width;
          h = view.height;
        } else if (fit_ != ImageFit::Natural) {
          auto sx = view.width / w, sy = view.height / h;
          auto scale = fit_ == ImageFit::Contain ? std::min(sx, sy) : std::max(sx, sy);
          w *= scale;
          h *= scale;
        }
        Rect dest{view.x + (view.width - w) * alignment_.x,
          view.y + (view.height - h) * alignment_.y,
          w,
          h};
        recorder.save();
        recorder.clipRect(view);
        recorder.drawImage(source_, pixels(), dest, opacity_, filter_);
        recorder.restore();
      }

    protected:
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return intrinsicSize();
      }

    private:
      core::Rect<int> pixels() const {
        auto size = source_->size();
        return crop_.value_or(core::Rect<int>{0, 0, size.width, size.height});
      }

      graphics::ImageResource source_;
      std::optional<core::Rect<int>> crop_;
      ImageFit fit_ = ImageFit::Contain;
      Vec2 alignment_{.5f, .5f};
      float opacity_ = 1;
      graphics::Filter filter_ = graphics::Filter::Bilinear;
  };
}  // namespace ladybyte::ui
