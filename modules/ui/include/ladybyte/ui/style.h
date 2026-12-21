#pragma once
#include <ladybyte/ui/theme.h>

#include <optional>

namespace ladybyte::ui::detail {
  /// Only specified properties override theme defaults.
  struct CssStyle {
      std::optional<Color> foreground, background, border, placeholder;
      std::optional<float> radius, borderWidth, fontSize, width, height, gap;
      std::optional<Insets> padding, margin;
      std::optional<bool> bold, italic, scrollable;
      graphics::ImageResource backgroundImage;
      std::optional<std::string> family;
      void apply(Style&) const;
  };
}  // namespace ladybyte::ui::detail
