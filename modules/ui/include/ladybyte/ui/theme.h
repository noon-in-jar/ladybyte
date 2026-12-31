#pragma once
#include <ladybyte/ui/theme_tokens.h>
#if defined(LB_UI_WEB) || defined(LB_UI_IOS) || defined(LB_UI_APPKIT)
namespace ladybyte::ui { struct Theme : ThemeDefinition {}; }
#else
#include <ladybyte/animation.h>
#include <ladybyte/graphics/canvas.h>
#include <ladybyte/ui/export.h>
#include <ladybyte/ui/layout.h>
#include <ladybyte/ui/widget_types.h>
#include <ladybyte/ui/detail/css_values.h>

#include <array>
#include <optional>

namespace ladybyte::ui {
  /// One transition configuration shared by the selected properties.
  struct Transition {
      std::string property = "all";
      animation::Seconds duration{}, delay{};
      animation::Easing timing = animation::Easing::ease();
  };

  /// Native panel scrollbar presentation. None leaves scrolling enabled.
  enum class ScrollbarWidth { Auto, Thin, None };

  /// Resolved colors, border geometry, padding and font.
  struct Style {
      Color background{0, 0, 0, 0}, foreground{32, 39, 52}, border{175, 182, 196};
      float borderWidth{}, radius{};
      Insets padding{};
      text::FontDescriptor font{};
      bool scrollable{};
      std::optional<float> width{}, height{};
      std::optional<Insets> margin{};
      std::optional<float> gap{};
      Color placeholder{116, 121, 130};
      detail::GeneratedTextPair generatedText;
      graphics::ImageResource backgroundImage{};
      Transition transition{};
      detail::Frame frame{};
      std::optional<bool> scrollX, scrollY;
      ScrollbarWidth scrollbarWidth = ScrollbarWidth::Auto;
      /// Zero selects the auto/thin default; positive values are logical pixels.
      float scrollbarSize{};
      std::optional<ListStyle> listStyleType;
      Direction direction = Direction::LeftToRight;
      /// Explicit inherited text direction, absent for content-based detection.
      std::optional<Direction> textDirection;
      std::optional<detail::ColorScheme> colorScheme;
      std::optional<float> minWidth, maxWidth, minHeight, maxHeight;
      std::optional<Align> alignSelf;
      /// Optional token-theme control details. Native legacy themes leave these unset.
      std::optional<WidgetTheme> widgetTheme;
      float minimumHeight{};
      std::optional<Color> markerColor, backdropColor;
      std::optional<detail::SystemColor> markerComputedSystem;
      bool placeholderPseudoInherits{};
      std::optional<detail::ForcedColorAdjust> placeholderForcedColorAdjust;
      detail::PseudoColor backdropPresentation;
      detail::PercentageDimensions percentages;
      detail::PercentageSpacing spacingPercentages;
      bool backgroundCurrentColor{};
      detail::ForcedColorAdjust forcedColorAdjust=detail::ForcedColorAdjust::Auto;
      std::optional<detail::SystemColor> foregroundComputedSystem,backgroundComputedSystem,placeholderComputedSystem;
      bool foregroundInherits{};
      // Used paint metadata is distinct from the original author role.
      std::optional<detail::SystemColor> forcedUsedInkRole;
  };

  /// Base styles and interaction colors for one tree.
  struct LB_UI_API Theme : ThemeDefinition {
      Style panel{{250, 251, 253}};
      Style toolbar{{230, 233, 239}, {32, 39, 52}, {175, 182, 196}, 0, 0, {8, 6, 8, 6}};
      Style label{};
      Style button{{255, 255, 255}, {32, 39, 52}, {175, 182, 196}, 1, 5, {12, 6, 12, 6}};
      Color hover{223, 234, 255}, pressed{178, 204, 249}, focus{46, 97, 192},
        disabled{137, 143, 154};
      // Resolved tokens used by custom theme subclasses. Existing legacy
      // Themes without tokens keep their previous behavior.
      std::optional<ThemeTokens> palette;
      static Theme fromTokens(ThemeTokens);
      /// Return a copy of the base style adjusted for state.
      Style resolve(Type, State) const;
  };
}  // namespace ladybyte::ui

#endif
namespace ladybyte::ui {
  /// Material owns its own variant names; no global theme registry or enum.
  class MaterialTheme final : public Theme {
    public:
      explicit MaterialTheme(std::string variant = "system") : variant_(std::move(variant)) {
        (void)materialTokens(variant_);
      }
      std::string_view name() const override { return "Material"; }
      std::string_view variant() const override { return variant_; }
      std::optional<ThemeTokens> tokens(bool systemDark) const override {
        return materialTokens(variant_, systemDark);
      }
    private:
      std::string variant_;
  };
}
