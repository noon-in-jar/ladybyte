# Math

GLM aliases used by geometry, transforms and drawing. Include `<ladybyte/core/math/types.h>`.

## Example

```cpp
math::Vec2 location{1, 2};
math::IVec3 cell{1, 2, 3};
math::UVec4 channels{255};
math::DVec2 precise{0.25};
math::Mat3 identity{1};
math::Mat4T<double> world{1};
math::Quat rotation{1, 0, 0, 0};
```

## Behavior and constraints

Vec2 through Vec4 default to float. Prefix I, U or D for signed integer, unsigned integer or double. Mat2 through Mat4 are square. Use Vec2T through Vec4T, Mat2T through Mat4T or QuatT with an explicit scalar. [Transform3D](Transform3D.md) expects normalized rotation.

[API Reference · math](api:math)
