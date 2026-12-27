#pragma once
#include <ladybyte/core/geometry/insets.h>
#include <ladybyte/core/geometry/size.h>

#include <limits>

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

  /// Parent layout options. Margins lie outside assigned bounds.
  struct Box {
      Constraints limits;
      Insets margin{};
      bool expand{};
      Align align = Align::Stretch;
      bool operator==(const Box&) const = default;
  };
}  // namespace ladybyte::ui
