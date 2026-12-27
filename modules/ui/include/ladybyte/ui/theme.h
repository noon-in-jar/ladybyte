#pragma once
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
      graphics::ImageResource backgroundImage{};
      Transition transition{};
      detail::Frame frame{};
      std::optional<bool> scrollX, scrollY;
      ScrollbarWidth scrollbarWidth = ScrollbarWidth::Auto;
      /// Zero selects the auto/thin default; positive values are logical pixels.
      float scrollbarSize{};
      Direction direction = Direction::LeftToRight;
      /// Explicit inherited text direction, absent for content-based detection.
      std::optional<Direction> textDirection;
      std::optional<float> minWidth, maxWidth, minHeight, maxHeight;
      std::optional<Align> alignSelf;
  };

  /// Base styles and interaction colors for one tree.
  struct LB_UI_API Theme {
      Style panel{{250, 251, 253}};
      Style toolbar{{230, 233, 239}, {32, 39, 52}, {175, 182, 196}, 0, 0, {8, 6, 8, 6}};
      Style label{};
      Style button{{255, 255, 255}, {32, 39, 52}, {175, 182, 196}, 1, 5, {12, 6, 12, 6}};
      Color hover{223, 234, 255}, pressed{178, 204, 249}, focus{46, 97, 192},
        disabled{137, 143, 154};
      /// Return a copy of the base style adjusted for state.
      Style resolve(Type, State) const;
  };
}  // namespace ladybyte::ui
