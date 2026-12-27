#pragma once
#include <ladybyte/graphics/color.h>
#include <array>
#include <cmath>
#include <stdexcept>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace ladybyte::ui {
  /// Renderer-neutral semantic colors, geometry and interaction-state tokens.
  struct ThemeTokens {
      using Color = graphics::Color;
      Color primary, onPrimary, primaryContainer, onPrimaryContainer;
      Color secondaryContainer, onSecondaryContainer;
      Color surface, onSurface, surfaceContainer, onSurfaceVariant, outline, outlineVariant;
      Color error, onError, scrim;
      float bodySize = 16, labelSize = 14;
      float radiusSmall = 8, radiusMedium = 12, radiusLarge = 24;
      float spacing = 8, controlHeight = 40;
      std::array<float, 6> elevation{0, 1, 3, 6, 8, 12};
      float hoverOpacity = .08f, focusOpacity = .12f, pressedOpacity = .12f;
      float disabledContentOpacity = .38f, disabledContainerOpacity = .12f;
      bool dark{};
      bool operator==(const ThemeTokens&) const = default;
  };

  inline void validateThemeTokens(const ThemeTokens& t) {
    for (float value : {t.bodySize, t.labelSize, t.radiusSmall, t.radiusMedium,
      t.radiusLarge, t.spacing, t.controlHeight})
      if (!std::isfinite(value) || value < 0 || value > 10000)
        throw std::invalid_argument("Invalid theme length");
    if (t.bodySize == 0 || t.labelSize == 0)
      throw std::invalid_argument("Theme font size must be positive");
    for (float value : t.elevation)
      if (!std::isfinite(value) || value < 0 || value > 10000)
        throw std::invalid_argument("Invalid theme elevation");
    for (float value : {t.hoverOpacity, t.focusOpacity, t.pressedOpacity,
      t.disabledContentOpacity, t.disabledContainerOpacity})
      if (!std::isfinite(value) || value < 0 || value > 1)
        throw std::invalid_argument("Invalid theme opacity");
  }

  // Static semantic color roles, shared by all renderers; no dynamic-color
  // algorithm, icon library or third-party theme runtime is required.
  inline ThemeTokens materialTokens(std::string_view variant = "light", bool systemDark = false) {
    if (variant != "light" && variant != "dark" && variant != "system")
      throw std::invalid_argument("Unknown Material theme variant");
    if (variant == "dark" || (variant == "system" && systemDark)) {
      ThemeTokens dark = {{208, 188, 255}, {56, 30, 114}, {79, 55, 139}, {234, 221, 255},
        {74, 68, 88}, {232, 222, 248},
        {20, 18, 24}, {230, 225, 232}, {33, 31, 38}, {202, 196, 208}, {148, 143, 156}, {73, 69, 79},
        {242, 184, 181}, {96, 20, 16}, {0, 0, 0}};
      dark.dark = true;
      return dark;
    }
    return {{103, 80, 164}, {255, 255, 255}, {234, 221, 255}, {33, 0, 93},
      {232, 222, 248}, {29, 25, 43},
      {255, 251, 254}, {29, 27, 32}, {243, 237, 247}, {73, 69, 79}, {121, 116, 126}, {202, 196, 208},
      {179, 38, 30}, {255, 255, 255}, {0, 0, 0}};
  }
  /// Shared polymorphic contract. A theme chooses its own variants.
  struct ThemeDefinition {
      virtual ~ThemeDefinition() = default;
      virtual std::string_view name() const { return "Native"; }
      virtual std::string_view variant() const { return "native"; }
      virtual std::optional<ThemeTokens> tokens(bool /*systemDark*/) const { return std::nullopt; }
  };
}  // namespace ladybyte::ui
