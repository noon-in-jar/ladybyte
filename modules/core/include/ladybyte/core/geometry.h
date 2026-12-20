#pragma once

namespace ladybyte::core {
  struct Vec2 {
      float x{}, y{};
  };

  struct Size {
      float width{}, height{};
  };

  struct Rect {
      float x{}, y{}, width{}, height{};

      bool contains(Vec2 p) const {
        return p.x >= x && p.x < x + width && p.y >= y && p.y < y + height;
      }
  };

  struct Insets {
      float left{}, top{}, right{}, bottom{};
  };

  struct Transform2D {
      float xx = 1, yx = 0, xy = 0, yy = 1, x0 = 0, y0 = 0;
  };
}  // namespace ladybyte::core
