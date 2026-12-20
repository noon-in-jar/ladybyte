# Transform3D

Floating-point transform with identity defaults. Supply a unit quaternion.

## Example

```cpp
core::Transform3D t;
t.position = {5, 6, 7};
t.rotation = math::Quat{0, 0, 1, 0};
t.scale.x = -1;
auto point = t.transform_point(math::Vec3{1});
auto direction = t.transform_vector(math::Vec3{1});
auto forward = t.matrix();
auto inverse = t.inverse_matrix();
core::Transform3DT<double> precise;
```

## Behavior and constraints

Column vectors undergo scale, rotation, then translation. Directions omit translation. Negative scales reflect axes. A zero scale makes inverse_matrix throw std::domain_error. See [math aliases](Math.md).

[API Reference · core::Transform3DT](api:core::Transform3DT)
