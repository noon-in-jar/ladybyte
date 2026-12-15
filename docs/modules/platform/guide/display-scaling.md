# Display scale and coordinate spaces

Lay out controls in logical client units. Allocate CPU frames from the
current framebuffer width and height in pixels. Use reported per-axis
ratios when mapping pointer positions to pixels, and handle zero dimensions
while a surface is being attached or resized. `WindowScaleChanged` supplies
the backend’s uniform scalar. Pixel resize derives independent ratios.

Desktop position depends on the window system. Wayland has no global
position in this adapter. Mobile host sizing and browser backing pixels have
distinct coordinate rules. Avoid multiplying a backing pixel dimension by
scale again. See the [coordinate diagram](../architecture/surface-lifetime.md)
and [state inspection example](../examples/software-rendering.md).

## Convert logical coordinates to framebuffer coordinates

Query current state each frame. These coordinates can fall outside the drawable, so clip before indexing pixels.

```cpp
if (const auto *state = app.window(id);
    state && state->pixelWidth > 0 && state->pixelHeight > 0) {
    const ladybyte::app::Point logical{20, 12};
    const ladybyte::app::Point pixel{
        logical.x * state->scaleX, logical.y * state->scaleY,
    };
    std::cout << pixel.x << ", " << pixel.y << '\n';
}
```
