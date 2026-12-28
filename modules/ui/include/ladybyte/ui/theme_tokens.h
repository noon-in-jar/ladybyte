#pragma once
#include <ladybyte/graphics/color.h>
#include <ladybyte/ui/layout_types.h>
#include <ladybyte/ui/widget_types.h>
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
  /// A renderer-independent control treatment. Content and indicator colors
  /// are separate so a checked control does not recolor its label.
  struct WidgetTheme {
      using Color = graphics::Color;
      Color background{0, 0, 0, 0}, foreground, border, placeholder;
      Color indicator, onIndicator, inactiveTrack, selection;
      float radius{}, borderWidth{}, fontSize{}, minimumHeight{}, pressedOpacity{};
      Insets padding{};
      bool focusRing{};
  };

  inline graphics::Color themeMix(graphics::Color base, graphics::Color layer, float opacity) {
    auto channel = [opacity](auto a, auto b) {
      return static_cast<std::uint8_t>(a + (float(b) - a) * opacity + .5f);
    };
    return {channel(base.red, layer.red), channel(base.green, layer.green),
      channel(base.blue, layer.blue), channel(base.alpha, layer.alpha)};
  }

  /// Material-inspired default widget roles for any token-producing Theme.
  /// Legacy/native themes never enter this resolver; renderers apply author
  /// overrides afterwards and keep their own platform accessibility behavior.
  inline WidgetTheme widgetTheme(const ThemeTokens& t, Type type, State state = {}) {
    WidgetTheme a;
    a.foreground = t.onSurface;
    a.border = t.outline;
    a.placeholder = t.onSurfaceVariant;
    a.indicator = t.primary;
    a.onIndicator = t.onPrimary;
    a.inactiveTrack = t.outlineVariant;
    a.selection = t.primaryContainer;
    a.fontSize = t.bodySize;
    if (isHeading(type)) a.fontSize *= headingScale(type);
    if (type == Type::Blockquote) a.padding = {16,0,0,0};
    a.pressedOpacity = t.pressedOpacity;
    const auto disabledContent = themeMix(t.surface, t.onSurface, t.disabledContentOpacity);
    const auto disabledContainer = themeMix(t.surface, t.onSurface, t.disabledContainerOpacity);
    const bool toggle = type == Type::CheckBox || type == Type::RadioButton || type == Type::Switch;
    const bool field = type == Type::TextInput || type == Type::TextArea || type == Type::SpinBox
      || type == Type::FileInput || type == Type::ComboBox || type == Type::Select || type == Type::ColorPicker
      || type == Type::DatePicker;
    const bool action = type == Type::Button || type == Type::Summary;
    const bool range = type == Type::Slider;
    const bool interactive = action || field || toggle || range || type == Type::ScrollBar;
    if (type == Type::Panel || isOverlayType(type)) a.background = t.surface;
    if (type == Type::Toolbar || type == Type::MenuBar) {
      a.background = t.surfaceContainer;
      a.padding = {t.spacing, t.spacing * .75f, t.spacing, t.spacing * .75f};
    }
    if (action) {
      a.background = t.primary;
      a.foreground = t.onPrimary;
      a.radius = t.radiusLarge;
      a.fontSize = t.labelSize;
      a.padding = {t.spacing * 2, t.spacing * 1.25f, t.spacing * 2, t.spacing * 1.25f};
      a.minimumHeight = t.controlHeight;
    } else if (field) {
      a.background = t.surface;
      a.radius = t.radiusSmall;
      a.borderWidth = 1;
      a.padding = {t.spacing, t.spacing * .75f, t.spacing, t.spacing * .75f};
      if (type != Type::TextArea) a.minimumHeight = t.controlHeight;
    } else if (toggle) {
      a.radius = t.radiusLarge;
      a.padding = {t.spacing, t.spacing * .5f, t.spacing, t.spacing * .5f};
      a.minimumHeight = t.controlHeight;
      if (!state.checked && !(type==Type::CheckBox&&state.indeterminate)) {
        a.indicator = t.onSurfaceVariant;
        a.onIndicator = t.surface;
      }
    } else if (type == Type::Slider || type == Type::ProgressBar || type == Type::Meter) {
      a.foreground = t.primary;
      a.border = t.outlineVariant;
      if (range) a.minimumHeight = t.controlHeight;
    } else if (isRuleType(type)) {
      a.foreground = t.outlineVariant;
    } else if (type == Type::ScrollBar) {
      a.foreground = t.outline;
    }
    if (state.disabled && interactive) {
      a.foreground = disabledContent;
      a.placeholder = disabledContent;
      a.indicator = disabledContent;
      a.onIndicator = t.surface;
      a.inactiveTrack = disabledContainer;
      if (action || field) a.background = disabledContainer;
      if (field) a.border = disabledContent;
      if (range) a.border = disabledContainer;
    } else if (interactive) {
      const auto opacity = state.pressed ? t.pressedOpacity : state.hovered ? t.hoverOpacity : 0.f;
      if (opacity && action) a.background = themeMix(a.background, a.foreground, opacity);
      else if (opacity && (field || toggle))
        a.background = themeMix(t.surface, t.onSurface, opacity);
      if (state.focusVisible) {
        a.focusRing = true;
        if (field) a.border = t.primary;
      }
    }
    return a;
  }

  /// Shared polymorphic contract. A theme chooses its own variants.
  struct ThemeDefinition {
      virtual ~ThemeDefinition() = default;
      virtual std::string_view name() const { return "Native"; }
      virtual std::string_view variant() const { return "native"; }
      virtual std::optional<ThemeTokens> tokens(bool /*systemDark*/) const { return std::nullopt; }
  };
}  // namespace ladybyte::ui
