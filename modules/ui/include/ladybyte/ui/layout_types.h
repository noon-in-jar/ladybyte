#pragma once
#include <ladybyte/core/geometry/insets.h>
#include <ladybyte/core/geometry/size.h>

#include <limits>
#include <optional>
#include <algorithm>
#include <cmath>

namespace ladybyte::ui {
  using Insets = core::Insets<float>;
  using Size = core::Size<float>;
  /// Main axis of a panel.
  enum class Orientation {
    Horizontal,
    Vertical
  };
  /// Default toolbar spacing in logical units.
  inline constexpr float toolbarSpacing = 6;

  /// Inline direction, independent of the vertical block axis.
  enum class Direction { LeftToRight, RightToLeft };

  /// Placement along the cross axis.
  enum class Align {
    Start,
    Center,
    End,
    Stretch
  };
  constexpr float unbounded = std::numeric_limits<float>::infinity();

  /// Inclusive minimum and maximum logical sizes.
  struct Constraints {
      Size min{}, max{unbounded, unbounded};
      bool operator==(const Constraints&) const = default;
  };

  /// Independently definite content-box axes. An absent axis is intrinsic
  /// or otherwise unresolved; it is not the same as a definite zero.
  struct SizeReference {
      std::optional<float> width, height;
      bool operator==(const SizeReference&) const = default;
  };

  // Independently known viewport axes for CSS viewport-relative units.
  // Large is the default classic viewport; a fixed native window supplies
  // the same real logical bounds for all variants.
  struct ViewportUnitReferences {
      SizeReference small,large,dynamic;
      // A host-provided zero inset is distinct from an absent snapshot.
      std::optional<Insets> safeArea;
      static ViewportUnitReferences fixed(SizeReference value) {return {value,value,value};}
      bool operator==(const ViewportUnitReferences&) const = default;
  };

  namespace detail {
    inline SizeReference insetReference(SizeReference value, Insets edges) {
      if(value.width)value.width=std::max(0.f,*value.width-edges.left-edges.right);
      if(value.height)value.height=std::max(0.f,*value.height-edges.top-edges.bottom);
      return value;
    }
    // A finite maximum alone is not a definite size. Establish the
    // reference from an exact allocation, a fixed box or a known stretch
    // assignment, then remove the actual padding and border.
    inline SizeReference definiteContentReference(Constraints limits, Constraints available,
        Insets edges, SizeReference assigned = {}) {
      auto axis=[](float lo,float hi,float availableLo,float availableHi,std::optional<float> stretch) -> std::optional<float> {
        if(std::isfinite(availableHi)&&availableLo==availableHi)return availableHi;
        if(std::isfinite(hi)&&lo==hi)return std::clamp(hi,availableLo,availableHi);
        if(stretch&&std::isfinite(*stretch))
          return std::clamp(std::clamp(*stretch,lo,hi),availableLo,availableHi);
        return {};
      };
      return insetReference({axis(limits.min.width,limits.max.width,available.min.width,available.max.width,assigned.width),
        axis(limits.min.height,limits.max.height,available.min.height,available.max.height,assigned.height)},edges);
    }
  }

  /// Parent layout options. Margins lie outside assigned bounds.
  struct Box {
      Constraints limits;
      Insets margin{};
      bool expand{};
      Align align = Align::Stretch;
      bool operator==(const Box&) const = default;
  };
}  // namespace ladybyte::ui
