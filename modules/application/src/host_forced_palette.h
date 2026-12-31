#pragma once

#include <ladybyte/ui/detail/forced_colors.h>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>

namespace ladybyte::application::detail {
  // Host data is evidence, not an instruction to enable rendering. A host
  // can report a contrast theme without a coherent usable palette.
  struct HostForcedPalette {
    std::optional<bool> requested;
    std::optional<ui::detail::ForcedPalette> palette;
    bool operator==(const HostForcedPalette&) const = default;
  };

  enum class WindowsContrastColor : std::size_t {
    Window, WindowText, ButtonFace, ButtonText, GrayText, Highlight,
    HighlightText, Hotlight, Count
  };
  using WindowsContrastColors = std::array<std::optional<ui::Color>,
    static_cast<std::size_t>(WindowsContrastColor::Count)>;

  inline std::optional<ui::detail::ForcedPalette> windowsForcedPalette(const WindowsContrastColors& colors) {
    using Role=css::detail::SystemColor;
    using Native=WindowsContrastColor;
    if(!std::ranges::all_of(colors,[](const auto& color){return color&&color->alpha==255;}))
      return {};
    ui::detail::ForcedPalette result;
    const auto at=[&](Native color){return *colors[static_cast<std::size_t>(color)];};
    const auto map=[&](Native native,std::initializer_list<Role> roles) {
      for(auto role:roles)result.set(role,at(native));
    };
    // Windows exposes the contrast-theme semantic pairs, not all CSS
    // keywords independently. Alias unrepresented roles to an appropriate
    // actual pair rather than introducing a hard-coded accent or visited ink.
    map(Native::Window,{Role::Canvas,Role::Field});
    map(Native::WindowText,{Role::CanvasText,Role::FieldText});
    map(Native::ButtonFace,{Role::ButtonFace});
    map(Native::ButtonText,{Role::ButtonText,Role::ButtonBorder});
    map(Native::GrayText,{Role::GrayText});
    map(Native::Highlight,{Role::Highlight,Role::SelectedItem,Role::AccentColor,Role::Mark});
    map(Native::HighlightText,{Role::HighlightText,Role::SelectedItemText,Role::AccentColorText,Role::MarkText});
    map(Native::Hotlight,{Role::LinkText,Role::ActiveText,Role::VisitedText});

    // Classify the actual Canvas pair rather than trusting the theme name.
    // 7:1 and 2.5:1 match the browser's Windows forced-contrast thresholds;
    // a middle ratio is custom (not a claim that every role has that ratio).
    const auto luminance=[](ui::Color color) {
      const auto linear=[](double byte) {
        const double value=byte/255.;
        return value<=.04045?value/12.92:std::pow((value+.055)/1.055,2.4);
      };
      return .2126*linear(color.red)+.7152*linear(color.green)+.0722*linear(color.blue);
    };
    const auto background=luminance(at(Native::Window)), foreground=luminance(at(Native::WindowText));
    const auto ratio=(std::max(background,foreground)+.05)/(std::min(background,foreground)+.05);
    result.contrast=ratio>=7.?css::MediaContrast::More:
      ratio<=2.5?css::MediaContrast::Less:css::MediaContrast::Custom;
    if(!result.complete())return {};
    return result;
  }

  // A setting may change while Win32's individual colors are being read.
  // Read two complete sets and bracket them with the preference: only
  // stable observations become a snapshot. Failure is not an off reading.
  template<class ReadMode,class ReadColors>
  HostForcedPalette sampleWindowsForcedPalette(ReadMode&& readMode,ReadColors&& readColors) {
    const auto before=readMode();
    if(before!=true)return {before,{}};
    const auto first=readColors();
    const auto middle=readMode();
    if(middle!=true)return {middle,{}};
    const auto second=readColors();
    const auto after=readMode();
    if(after!=true)return {after,{}};
    if(first!=second)return {true,{}};
    return {true,windowsForcedPalette(second)};
  }

#if defined(_WIN32)
  HostForcedPalette readWindowsForcedPalette() noexcept;
#endif
}
