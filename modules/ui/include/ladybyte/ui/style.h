#pragma once
#include <ladybyte/ui/theme.h>

#include <optional>

namespace ladybyte::ui::detail {
  struct Transitions;

  /// Only specified properties override theme defaults.
  struct CssStyle : BasicCssStyle {
      std::optional<bool> scrollX, scrollY;
      std::optional<ScrollbarWidth> scrollbarWidth;
      std::optional<float> scrollbarSize;
      graphics::ImageResource backgroundImage;
      std::optional<std::string> property;
      std::optional<animation::Seconds> duration, delay;
      std::optional<animation::Easing> timing;
      void apply(Style&, SizeReference = {}) const;
  };
}  // namespace ladybyte::ui::detail
