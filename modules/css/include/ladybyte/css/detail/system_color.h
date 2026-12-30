#pragma once
#include <ladybyte/css/detail/color.h>

namespace ladybyte::css::detail {
  // CSS Color 4 §6.2 and Appendix A. These are semantic roles, not
  // literal sRGB values. Deprecated names share the modern role.
  enum class SystemColor {
    AccentColor, AccentColorText, ActiveText, ButtonBorder, ButtonFace, ButtonText,
    Canvas, CanvasText, Field, FieldText, GrayText, Highlight, HighlightText,
    LinkText, Mark, MarkText, SelectedItem, SelectedItemText, VisitedText
  };
  inline std::optional<SystemColor> systemColor(std::string_view source) {
    auto name=colorKeyword(source);
    if(!name)return {};
    using C=SystemColor;
    constexpr std::pair<std::string_view,C> names[]={
      {"accentcolor",C::AccentColor},{"accentcolortext",C::AccentColorText},{"activetext",C::ActiveText},
      {"buttonborder",C::ButtonBorder},{"buttonface",C::ButtonFace},{"buttontext",C::ButtonText},
      {"canvas",C::Canvas},{"canvastext",C::CanvasText},{"field",C::Field},{"fieldtext",C::FieldText},
      {"graytext",C::GrayText},{"highlight",C::Highlight},{"highlighttext",C::HighlightText},
      {"linktext",C::LinkText},{"mark",C::Mark},{"marktext",C::MarkText},
      {"selecteditem",C::SelectedItem},{"selecteditemtext",C::SelectedItemText},{"visitedtext",C::VisitedText},
      {"activeborder",C::ButtonBorder},{"activecaption",C::Canvas},{"appworkspace",C::Canvas},
      {"background",C::Canvas},{"buttonhighlight",C::ButtonFace},{"buttonshadow",C::ButtonFace},
      {"captiontext",C::CanvasText},{"inactiveborder",C::ButtonBorder},{"inactivecaption",C::Canvas},
      {"inactivecaptiontext",C::GrayText},{"infobackground",C::Canvas},{"infotext",C::CanvasText},
      {"menu",C::Canvas},{"menutext",C::CanvasText},{"scrollbar",C::Canvas},
      {"threeddarkshadow",C::ButtonBorder},{"threedface",C::ButtonFace},{"threedhighlight",C::ButtonBorder},
      {"threedlightshadow",C::ButtonBorder},{"threedshadow",C::ButtonBorder},
      {"window",C::Canvas},{"windowframe",C::ButtonBorder},{"windowtext",C::CanvasText}
    };
    for(auto [keyword,role]:names)if(*name==keyword)return role;
    return {};
  }
}
