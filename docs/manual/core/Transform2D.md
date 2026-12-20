# Transform2D

Floating-point transform with identity defaults. Rotation is in radians.

## Example

```cpp
core::Transform2D t;
t.position = {5, 6};
t.rotation = 0.5f;
t.scale.x = -1;
auto point = t.transform_point(math::Vec2{1});
auto direction = t.transform_vector(math::Vec2{1});
auto forward = t.matrix();
auto inverse = t.inverse_matrix();
core::Transform2DT<double> precise;
```

## Behavior and constraints

Column vectors undergo scale, rotation, then translation. Directions omit translation. Negative scales reflect axes. A zero scale makes inverse_matrix throw std::domain_error. See [math aliases](Math.md).

[API Reference · core::Transform2DT](api:core::Transform2DT)
