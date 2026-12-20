# Rect

Axis-aligned origin and extent. The top and left edges are inclusive. Right and bottom are exclusive.

## Example

```cpp
core::Rect<int> pixels{0, 0, 20, 10};
bool inside = pixels.contains({19, 9});
core::Rect<float> logical{0, 0, 10.5f, 0};
bool empty = logical.empty();
```

## Behavior and constraints

Both extents must be positive for a nonempty rectangle. Integral containment compares distances to avoid overflow at the far edge. Match the scalar to the point and to the consumer, such as [Surface](../graphics/Surface.md).

[API Reference · core::Rect](api:core::Rect)
