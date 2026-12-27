#pragma once
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
  #include <ladybyte/ui/detail/portable_widgets.h>
#else
#include <ladybyte/ui/element.h>
#include <ladybyte/ui/image_model.h>
#include <ladybyte/ui/picture_model.h>

#include <algorithm>

namespace ladybyte::ui {
  /// Present a decoded raster or a public resource URI.
  class LB_UI_API Image : public Element, public detail::ImageModel {
    public:
      /// Create an empty, noninteractive image.
      Image() : Image(Type::Image) {}

      const Sources& sources() const { return sources_; }
      void setSources(Sources);

      using detail::ImageModel::setSource;
      /// Retain a decoded resource. Pass null to clear the source.
      void setSource(graphics::ImageResource value) {
        if (widgetType()==Type::Picture) throw std::invalid_argument("Picture requires bundle URI fallback");
        forgetUri();
        pending_ = false;
        source_ = std::move(value);
        invalidateLayout();
      }

      /// Select source pixels, or nullopt for the full raster.
      void setSourceRect(std::optional<core::Rect<int>> value) {
        crop_ = value;
        invalidateLayout();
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
        resolvePending();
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
        if (fit() == ImageFit::Stretch) {
          w = view.width;
          h = view.height;
        } else if (fit() != ImageFit::Natural) {
          auto sx = view.width / w, sy = view.height / h;
          auto scale = fit() == ImageFit::Contain ? std::min(sx, sy) : std::max(sx, sy);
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
      explicit Image(Type type) : Element(type) {}
      void attach(Context*) override;
      Size measureContent(Size, text::TextLayoutEngine&) override {
        return intrinsicSize();
      }

    private:
      void uriChanging(const std::string&) override;
      void fitChanging(ImageFit) override { invalidatePaint(); }
      void resolvePending() const;
      core::Rect<int> pixels() const {
        auto size = source_->size();
        return crop_.value_or(core::Rect<int>{0, 0, size.width, size.height});
      }

      void refreshPicture(const ViewportMetrics&);
      Sources sources_;
      core::EventConnection viewportConnection_;
      mutable std::vector<std::string> candidates_;
      mutable graphics::ImageResource source_;
      mutable bool pending_{};
      std::optional<core::Rect<int>> crop_;
      Vec2 alignment_{.5f, .5f};
      float opacity_ = 1;
      graphics::Filter filter_ = graphics::Filter::Bilinear;
  };
  /// Responsive raster with ordered, nonvisual Source values.
  class LB_UI_API Picture final : public Image {
    public:
      Picture() : Image(Type::Picture) {}
      explicit Picture(Sources sources) : Picture() { setSources(std::move(sources)); }
  };
}  // namespace ladybyte::ui
#endif  // LB_UI_WEB || LB_UI_IOS || LB_UI_APPKIT
