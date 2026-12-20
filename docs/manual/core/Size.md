# Size

Stores width and height in the caller’s units. Both default to zero.

## Example

```cpp
core::Size<int> pixels{800, 600};
core::Size<float> logical{400, 300};
bool changed = pixels != core::Size<int>{};
```

## Behavior and constraints

Equality compares both dimensions exactly. The type performs no conversion between logical UI units and physical surface pixels.

[API Reference · core::Size](api:core::Size)
