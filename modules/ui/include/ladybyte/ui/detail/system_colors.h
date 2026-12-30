#pragma once
#include <ladybyte/css/detail/system_color.h>
#include <ladybyte/ui/theme_tokens.h>

namespace ladybyte::ui::detail {
  using SystemColor=css::detail::SystemColor;
  using graphics::Color;
  // Select a readable ink for a native accent/mark when the platform
  // doesn't supply a paired foreground (WCAG relative luminance).
  inline Color contrastingSystemInk(Color background) {
    auto linear=[](uint8_t channel) {
      const double v=channel/255.;
      return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);
    };
    const double luminance=.2126*linear(background.red)+.7152*linear(background.green)+.0722*linear(background.blue);
    return (luminance+.05)/.05 >= 1.05/(luminance+.05)?Color{0,0,0}:Color{255,255,255};
  }
  // Shared semantic theme tokens are renderer-independent. Links use the
  // primary role without consulting navigation history; selections share
  // the existing widget selection palette.
  inline Color themeSystemColor(const ThemeTokens& t,SystemColor role) {
    switch(role) {
      case SystemColor::Canvas: case SystemColor::Field:return t.surface;
      case SystemColor::CanvasText: case SystemColor::FieldText:return t.onSurface;
      case SystemColor::ButtonFace: case SystemColor::AccentColor:return t.primary;
      case SystemColor::ButtonText: case SystemColor::AccentColorText:return t.onPrimary;
      case SystemColor::ButtonBorder:return t.outline;
      case SystemColor::GrayText:return widgetTheme(t,Type::TextInput,{.disabled=true}).foreground;
      case SystemColor::Highlight: case SystemColor::SelectedItem:return t.primaryContainer;
      case SystemColor::HighlightText: case SystemColor::SelectedItemText:return t.onPrimaryContainer;
      case SystemColor::Mark:return t.secondaryContainer;
      case SystemColor::MarkText:return t.onSecondaryContainer;
      case SystemColor::LinkText: case SystemColor::VisitedText: case SystemColor::ActiveText:return t.primary;
    }
    return t.onSurface;
  }
}
