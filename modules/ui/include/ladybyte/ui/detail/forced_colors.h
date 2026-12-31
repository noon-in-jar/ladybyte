#pragma once

#include <ladybyte/css/detail/color_space_conversion.h>
#include <ladybyte/css/detail/system_color.h>
#include <ladybyte/css/media.h>
#include <ladybyte/ui/detail/css_values.h>

#include <algorithm>
#include <array>
#include <optional>

namespace ladybyte::ui::detail {
  // A palette is supplied by the actual renderer/host, never synthesized
  // from a contrast preference. Incomplete or non-opaque system colors
  // cannot enable this palette. Missing values are not default black.
  struct ForcedPalette {
    static constexpr std::size_t size=static_cast<std::size_t>(SystemColor::VisitedText)+1;
    std::array<std::optional<Color>,size> roles{};
    std::optional<css::MediaContrast> contrast;
    bool operator==(const ForcedPalette&) const = default;

    void set(SystemColor role,Color value) { roles.at(static_cast<std::size_t>(role))=value; }
    std::optional<Color> get(SystemColor role) const {
      return roles.at(static_cast<std::size_t>(role));
    }
    bool complete() const {
      return std::ranges::all_of(roles,[](const auto& value){return value&&value->alpha==255;});
    }
    // CSS Color Adjustment: a clearly dark/light Canvas determines the
    // preferred scheme. The intermediate band leaves the choice to the UA.
    std::optional<bool> canvasDark() const {
      const auto canvas=get(SystemColor::Canvas);
      if(!canvas||canvas->alpha!=255)return {};
      const auto lab=css::detail::convertColorSpace(
        css::detail::srgbColorValue(canvas->red,canvas->green,canvas->blue),
        css::detail::FunctionalColorSpace::Lab);
      if(!lab.channels[0])return {};
      if(*lab.channels[0]<33.)return true;
      if(*lab.channels[0]>67.)return false;
      return {};
    }
  };

  struct ForcedPaintColor {
    Color color;
    // Keep semantic roles separate from author-computed RGB. A descendant
    // can inherit a used role without comparing coincident channel values.
    std::optional<SystemColor> role;
    bool operator==(const ForcedPaintColor&) const = default;
  };

  enum class ForcedInkKind { Canvas, Button, Field, Link, Disabled, Selected, Mark, Accent };

  inline SystemColor forcedInkRole(ForcedInkKind kind) {
    switch(kind) {
      case ForcedInkKind::Button:return SystemColor::ButtonText;
      case ForcedInkKind::Field:return SystemColor::FieldText;
      case ForcedInkKind::Link:return SystemColor::LinkText;
      case ForcedInkKind::Disabled:return SystemColor::GrayText;
      case ForcedInkKind::Selected:return SystemColor::SelectedItemText;
      case ForcedInkKind::Mark:return SystemColor::MarkText;
      case ForcedInkKind::Accent:return SystemColor::AccentColorText;
      default:return SystemColor::CanvasText;
    }
  }

  inline SystemColor forceBackgroundRole(SystemColor foreground) {
    using C=SystemColor;
    switch(foreground) {
      case C::Canvas:return C::CanvasText;
      case C::ButtonText:return C::ButtonFace;
      case C::ButtonFace:return C::ButtonText;
      case C::FieldText:return C::Field;
      case C::Field:return C::FieldText;
      case C::HighlightText:return C::Highlight;
      case C::Highlight:return C::HighlightText;
      case C::SelectedItemText:return C::SelectedItem;
      case C::SelectedItem:return C::SelectedItemText;
      case C::MarkText:return C::Mark;
      case C::Mark:return C::MarkText;
      case C::AccentColorText:return C::AccentColor;
      case C::AccentColor:return C::AccentColorText;
      // Link/visited/active/disabled ink belongs on the canvas.
      default:return C::Canvas;
    }
  }

  // Pure used-color projection, never changes original author cascade.
  // Explicit system keywords always resolve through the supplied palette,
  // even when an author opts out of automatic color replacement.
  inline std::optional<ForcedPaintColor> forcedInk(const ForcedPalette& palette,
      ForcedColorAdjust adjust,Color author,std::optional<SystemColor> authoredRole,
      ForcedInkKind kind,bool inheritsColor=false,std::optional<ForcedPaintColor> parent={}) {
    if(!palette.complete())return {};
    if(adjust==ForcedColorAdjust::PreserveParentColor&&inheritsColor&&parent)return parent;
    if(authoredRole)return ForcedPaintColor{*palette.get(*authoredRole),authoredRole};
    if(adjust!=ForcedColorAdjust::Auto)return ForcedPaintColor{author,{}};
    const auto role=inheritsColor&&parent&&parent->role?*parent->role:forcedInkRole(kind);
    return ForcedPaintColor{*palette.get(role),role};
  }

  // Ordinary controls establish their own semantic UA roles; inheriting
  // arbitrary authored ink from a canvas must not turn a control into a
  // canvas. Inline/pseudo descendants still use forcedInk and inherit the
  // actual used role. Explicit system keywords and opt-outs remain intact.
  inline std::optional<ForcedPaintColor> forcedWidgetInk(const ForcedPalette& palette,
      ForcedColorAdjust adjust,Color author,std::optional<SystemColor> authoredRole,
      ForcedInkKind kind,bool disabled,bool inheritsColor=false,
      std::optional<ForcedPaintColor> parent={}) {
    const bool ownRole=kind==ForcedInkKind::Button||kind==ForcedInkKind::Field||disabled;
    return forcedInk(palette,adjust,author,authoredRole,
        disabled?ForcedInkKind::Disabled:kind,
        inheritsColor&&!(adjust==ForcedColorAdjust::Auto&&ownRole),parent);
  }

  inline std::optional<ForcedPaintColor> forcedBackground(const ForcedPalette& palette,
      ForcedColorAdjust adjust,Color author,std::optional<SystemColor> authoredRole,
      ForcedPaintColor ink,ForcedInkKind surfaceKind=ForcedInkKind::Canvas) {
    if(!palette.complete())return {};
    if(authoredRole)return ForcedPaintColor{*palette.get(*authoredRole),authoredRole};
    if(adjust!=ForcedColorAdjust::Auto)return ForcedPaintColor{author,{}};
    // GrayText has no unique paired background; preserve the kind of
    // surface (button, field, canvas) rather than inventing one.
    const auto inkRole=ink.role==SystemColor::GrayText?forcedInkRole(surfaceKind):
      ink.role.value_or(SystemColor::CanvasText);
    const auto role=forceBackgroundRole(inkRole);
    auto color=*palette.get(role);
    color.alpha=author.alpha; // preserve the author's transparency
    return ForcedPaintColor{color,role};
  }

  // A control's surface has a semantic role independent of its text.
  // An explicit system foreground (e.g. LinkText) does not turn a button
  // into a canvas; an explicit system background still takes precedence.
  inline std::optional<ForcedPaintColor> forcedWidgetBackground(const ForcedPalette& palette,
      ForcedColorAdjust adjust,Color author,std::optional<SystemColor> authoredRole,
      ForcedPaintColor ink,ForcedInkKind kind) {
    if(!palette.complete())return {};
    if(adjust==ForcedColorAdjust::Auto&&!authoredRole&&
        (kind==ForcedInkKind::Button||kind==ForcedInkKind::Field)) {
      const auto role=kind==ForcedInkKind::Button?SystemColor::ButtonFace:SystemColor::Field;
      auto color=*palette.get(role);
      color.alpha=author.alpha;
      return ForcedPaintColor{color,role};
    }
    return forcedBackground(palette,adjust,author,authoredRole,ink,kind);
  }

}
