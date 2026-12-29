#pragma once

#include <ladybyte/core/events/event_dispatcher.h>
#include <ladybyte/ui/declarative/state.h>
#include <ladybyte/ui/layout_types.h>

#include <algorithm>
#include <cmath>

namespace ladybyte::ui {
  enum class ViewportOrientation { Unknown, Portrait, Landscape, Square };

  /// Optional distinct viewport chrome states, measured in logical host units.
  /// If the host has no separate expanding/retracting chrome, omit this
  /// value entirely and use the fixed host bounds. Missing variants in an
  /// explicit snapshot remain unavailable rather than becoming guessed sizes.
  struct ViewportVariants {
      std::optional<Size> small,large,dynamic;
      bool operator==(const ViewportVariants&) const = default;
  };

  /// Logical host dimensions and unsafe edge distances. Never physical pixels.
  struct ViewportMetrics {
      Size size{};
      Insets safeArea{};
      /// Physical display pixels per logical UI unit.
      float pixelRatio=1;
      std::optional<ViewportVariants> viewportVariants;
      ViewportUnitReferences cssViewportReferences() const {
        auto axes=[](const std::optional<Size>& value)->SizeReference {
          return value?SizeReference{value->width,value->height}:SizeReference{};
        };
        auto result=viewportVariants?ViewportUnitReferences{axes(viewportVariants->small),axes(viewportVariants->large),axes(viewportVariants->dynamic)}:
          ViewportUnitReferences::fixed({size.width,size.height});
        result.safeArea=safeArea;
        return result;
      }
      bool operator==(const ViewportMetrics&) const = default;

      /// Space available to interactive content after system insets.
      Size contentSize() const {
        return {std::max(0.f, size.width - safeArea.left - safeArea.right),
          std::max(0.f, size.height - safeArea.top - safeArea.bottom)};
      }

      float aspectRatio() const {
        return size.height > 0 ? size.width / size.height : 0;
      }

      ViewportOrientation orientation() const {
        if (size.width <= 0 || size.height <= 0) return ViewportOrientation::Unknown;
        if (size.width == size.height) return ViewportOrientation::Square;
        return size.width > size.height ? ViewportOrientation::Landscape
                                        : ViewportOrientation::Portrait;
      }
  };

  struct ViewportChanged final : core::Event {
      explicit ViewportChanged(ViewportMetrics value) : value(value) {}
      ViewportMetrics value;
  };

  namespace detail {
    inline ViewportMetrics normalizeViewport(ViewportMetrics value) {
      auto positive = [](float v) { return std::isfinite(v) ? std::max(0.f, v) : 0.f; };
      value.size = {positive(value.size.width), positive(value.size.height)};
      if(value.viewportVariants) {
        auto clean=[](std::optional<Size>& s) {
          if(s&&(!std::isfinite(s->width)||!std::isfinite(s->height)||s->width<0||s->height<0))s.reset();
        };
        clean(value.viewportVariants->small);clean(value.viewportVariants->large);clean(value.viewportVariants->dynamic);
      }
      if(!std::isfinite(value.pixelRatio)||value.pixelRatio<=0)value.pixelRatio=1;
      auto& i = value.safeArea;
      i.left = std::min(value.size.width, positive(i.left));
      i.right = std::min(value.size.width - i.left, positive(i.right));
      i.top = std::min(value.size.height, positive(i.top));
      i.bottom = std::min(value.size.height - i.top, positive(i.bottom));
      return value;
    }

    /// Convert a platform's safe rectangle in window units to logical UI units.
    /// The source and destination may have different x/y scales due to rounding.
    inline ViewportMetrics viewportFromSafeRect(Size logical, Size window,
      float x, float y, float width, float height) {
      if (!(window.width > 0 && window.height > 0)) return normalizeViewport({logical, {}});
      const float sx = logical.width / window.width, sy = logical.height / window.height;
      return normalizeViewport({logical, {x * sx, y * sy,
        (window.width - x - width) * sx, (window.height - y - height) * sy}});
    }

    /// Shared reactive state and typed change events. Hosts publish only changes;
    /// reading during a declarative render subscribes that render automatically.
    class ViewportState {
      public:
        ViewportMetrics get() const { return state_.get(); }
        core::EventDispatcher& events() { return events_; }
        bool set(ViewportMetrics value) {
          value = normalizeViewport(value);
          if (state_.get() == value) return false;
          state_.set(value);
          events_.publish(ViewportChanged{value});
          return true;
        }

      private:
        declarative::State<ViewportMetrics> state_{{}};
        core::EventDispatcher events_;
    };
  }
}  // namespace ladybyte::ui
