#pragma once
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/math/types.h>

#include <limits>

namespace ladybyte::ui {
  using Insets = core::Insets<float>;
  using Rect = core::Rect<float>;
  using Size = core::Size<float>;
  using math::Vec2;
  /// Main axis of a panel.
  enum class Orientation {
    Horizontal,
    Vertical
  };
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
