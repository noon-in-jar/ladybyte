# Ladybyte animation

Include `<ladybyte/animation.h>` and link `ladybyte::animation` (C++23).
The library depends only on the standard library. The CSS adapter and UI
consume it. No clock, scheduler or property registry is required.

```sh
cmake -S modules/animation -B build/animation -DBUILD_TESTING=OFF
cmake --build build/animation
```

Use finite chrono durations. `progress(elapsed - delay, duration)` returns
zero before start and one at or after completion. Nonpositive durations
complete at start. Pass that fraction to an owned `Easing` value. Default
construction is linear. Named factories provide ease, easeIn, easeOut and
easeInOut. Invalid cubicBezier and steps arguments return an empty optional.
See [supported parameters](../../docs/manual/css/Stylesheet.md).

Input is clamped to [0, 1] instead of extrapolating endpoint tangents.
Continuous curves map the endpoints to themselves. Cubics invert x by
bisection and preserve y overshoot. Steps take the right side at jumps,
including any initial jump. Pass true as the second argument for the
left side, including at the final boundary. Supply finite progress.

`interpolate(a, b, weight)` uses double linear interpolation with extrapolation.
Pass a fourth argument callable as `mix(a, b, weight)` returning the same
value type for custom properties. The caller chooses which values can mix
and how to handle out-of-range results.

See the [direct and UI example](../../docs/manual/ui/Styles.md).
