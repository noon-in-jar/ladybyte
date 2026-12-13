# Mathematics

Include `<ladybyte/math.h>` or a focused header under `<ladybyte/math/>`.
The API lives in `ladybyte::math`. Link `ladybyte::math` in a source build or
use the installed package.

```cmake
find_package(ladybyte CONFIG REQUIRED COMPONENTS math)
target_link_libraries(my_app PRIVATE ladybyte::math)
```

Math builds by default unless `LADYBYTE_MATH=OFF` or
`LADYBYTE_CORE_ONLY=ON`. It builds as a static library by default.
`BUILD_SHARED_LIBS=ON` selects a shared Math library. The source build can build
the `ladybyte-math` target by itself. The installed `math` component requires
no Core, native platform, or graphics libraries.

## Coordinate and storage conventions

- The world is right-handed. +X is right, +Y is up, and −Z is forward.
- UI coordinates have a top-left origin with +Y down. A positive numerical
  2D rotation appears clockwise on that screen. `Vec2::up()` always returns
  the mathematical +Y direction.
- Matrices store columns in order. `m[column][row]` accesses a column and
  `m(row, column)` accesses an element. Column vectors multiply on the right.
  `A * B * v` applies `B` first. Both projection builders map eye-space
  `z=-near` to depth 0 and `z=-far` to depth 1.
- `Radians` and `Degrees` have explicit constructors, and rotation and
  projection APIs take radians. Quaternion components are stored in
  `(x, y, z, w)` order, with `w` the scalar. Rotations are active and follow
  the right-hand rule. `fromEulerXYZ` turns about the fixed X, Y, and Z axes in
  that order, equivalent to `qZ * qY * qX`.
- Default precision is float32. `D` prefixes select double-precision angles,
  vectors, matrices, and quaternions. `IVec` and `UVec` use signed and unsigned
  32-bit components. TRS objects and geometry positions use float32, except
  `RectI`, which uses signed 32-bit endpoints. Geometric distances, ray
  parameters, plane offsets, and integer box centers and extents use double.
- Vectors default to zero. Matrices, quaternions, and TRS objects default to
  the identity. Values own their components. They need no initialization,
  allocation, or global context and can be copied or used independently on
  any thread. Synchronize concurrent writes to the same value as for other
  C++ objects.

## API reference

| Header | Public types and operations |
| --- | --- |
| `scalar.h` | `Pi<T>`, `Tau<T>`, `HalfPi<T>`, `E<T>`, `Epsilon<T>`, `Infinity<T>`. `abs`, `min`, `max`, `clamp`, `saturate`, `sign`, `floor`, `ceil`, `round`, `trunc`, `fract`, `mod`, `sqrt`, `inverseSqrt`, `pow`, `exp`, `log`, `log2`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `lerp`, `inverseLerp`, `remap`, `smoothstep`, `approximatelyEqual`, `isFinite`, `isNaN`, `isInfinity`. Scalar trigonometry uses radians. |
| `angle.h` | `Degrees`, `Radians`, `DDegrees`, `DRadians`. `toRadians` and `toDegrees` preserve precision. `wrap` maps to `[0, turn)`. `normalize` and signed `shortestAngularDistance(from, to)` use `[-halfTurn, halfTurn)`. Angle `lerp` follows that signed shortest path and normalizes its result. |
| `vector.h` | `Vec2/3/4`, `DVec2/3/4`, `IVec2/3/4`, `UVec2/3/4`. Construct from components or broadcast a scalar. Access with `[]` or `x()`, `y()`, `z()`, `w()` as available. Component arithmetic, scalar scaling and division, compound assignments, exact equality, `min`, `max`, `zero()`, `one()`, and applicable signed directions. Real vectors add `approximatelyEqual`, `dot`, `cross` (signed area in 2D, vector in 3D), `length`, `lengthSquared`, `distance`, `distanceSquared`, `normalize`, `normalizeSafe`, `project`, `reject`, `reflect`, `refract` and `lerp`. |
| `matrix.h` | `Mat2/3/4`, `DMat2/3/4`. Construct a diagonal matrix from a scalar or pass an array of columns. Provides `identity()`, `zero()`, matrix and vector multiplication, exact and approximate equality, `transpose`, `determinant`, `inverse`, `tryInverse`, `translationMatrix`, `rotationMatrix`, `scalingMatrix`, `orthographicRH_ZO`, `perspectiveRH_ZO`, `lookAtRH`, `transformPoint`, `transformDirection` and `projectPoint`. Affine builders use homogeneous 3×3 matrices in 2D and 4×4 in 3D. |
| `quaternion.h` | `Quat`, `DQuat`. Provides `identity()`, `fromAxisAngle`, `fromEulerXYZ`, `fromDirections`, `fromMatrix`, `toMat3`, `toMat4`, Hamilton product, `conjugate`, `inverse`, `normalize`, `rotate`, `lerp`, `nlerp`, `slerp` and `angularDistance`. |
| `transform.h` | `Transform2D`, `Transform3D`. Public `translation`, `rotation`, and `scale` fields, `toMatrix`, `compose`, `tryInverse`, `transformPoint`, and `transformDirection`. |
| `geometry.h` | `Rect` (same type as `AABB2`), `RectI`, `AABB3`, `Ray2/3`, `Plane`, `Circle`, `Sphere`. Bounds have `minimum` and `maximum` endpoints. Balls have a `center` and `radius`. Queries include validity, containment, closest point, distance, center, size, and bounds where the shape defines them. `intersection` returns the shared box. `overlaps` tests matching boxes, matching balls, ball/box, or sphere/plane. `intersect` queries ray/box, ray/ball, or ray/plane. |

## Numerical and error contracts

- Component and matrix indexes must be in range. For `clamp`, use ordered
  bounds. Floating-point functions otherwise follow standard IEEE behavior
  for infinities, NaNs, and domain errors where applicable. Standard-library
  interpolation expects finite inputs. `min` and `max` use ordinary ordered
  comparisons and keep the first argument when the comparison is false.
  `sign(NaN)` is zero. `mod` is floor-style and returns NaN for a zero divisor
  or a nonfinite argument. `inverseLerp`, `remap`, and `smoothstep` produce
  NaN for equal input endpoints. `round` rounds halfway cases away from zero.
- `approximatelyEqual` compares absolute differences below unit scale and
  relative differences above it. Default tolerance is eight machine epsilons
  for the selected type. It compares matching infinities as equal and any
  NaN as unequal. Tolerance must be finite and nonnegative.
- Integer component addition, subtraction, multiplication and negation wrap
  modulo 2³². Integer division truncates toward zero, returns zero for a zero
  divisor, and wraps the signed minimum divided by −1 back to the minimum.
  Scalar `abs` of a signed integer returns its unsigned magnitude.
- Vector `normalize` returns zero for zero or nonfinite vectors.
  `normalizeSafe` takes a caller-selected fallback and minimum length. It
  returns the fallback for a length at or below that threshold, a nonfinite
  vector, or a negative or nonfinite threshold. Length and normalization
  scale finite inputs to handle very small or very large vectors.
  Squared measures and dot products use the vector precision and can underflow
  or overflow. Projection onto a zero or nonfinite axis gives zero.
  Use unit normals for `reflect` and `refract`, a unit incident direction
  for `refract`, and a positive ratio of refractive indices. Total internal
  reflection returns the zero vector.
- `tryInverse` returns `std::nullopt` for nonfinite input, invalid tolerance,
  singularity, numerical degeneracy at the selected tolerance, or an inverse
  that overflows the output precision. The tolerance defaults to eight
  machine epsilons and applies to the absolute determinant after scaling each
  column by its largest magnitude. For affine 3×3 and 4×4 matrices, the
  determinant test uses the linear block alone. Use unchecked `inverse` only with a finite invertible matrix or
  quaternion and a representable result. Extremely ill-conditioned matrices
  can lose precision even when an inverse is available.
- Perspective requires a finite vertical field of view strictly between 0
  and π, a positive finite aspect, and `0 < near < far` with finite distances.
  Orthographic projection also permits `near = 0` and reversed horizontal or
  vertical bounds. Both reject collapsed axes and nonfinite or degenerate
  results. `lookAtRH` returns an empty result for a degenerate eye/target/up
  frame or a nonfinite result. It rejects view and up axes whose unit cross
  product magnitude is at most eight machine epsilons. `transformPoint` and
  `transformDirection` expect affine input and use homogeneous weights one and
  zero. Use
  `projectPoint` to divide by homogeneous `w`. It rejects zero `w` and
  nonfinite results, and leaves clipping to the caller.
- Quaternion `normalize`, vector rotation, and matrix conversion interpret a
  zero or nonfinite quaternion as identity. Axis-angle and direction
  construction yield identity for a zero or nonfinite direction. Use a
  finite angle, and pass a proper orthonormal rotation matrix to
  `fromMatrix`. Quaternion `lerp` interpolates raw components.
  `nlerp` and `slerp` normalize and choose the shortest arc. `angularDistance`
  identifies opposite quaternion signs as the same rotation and returns an
  unsigned angle in `[0, π]`.
- Transforms form `T * R * S`. `compose(parent, local)` and
  `tryInverse(transform)` return matrices. Combining rotated frames with
  nonuniform scaling can introduce shear, so an arbitrary result can exceed
  what the TRS fields represent. Keep the matrix for subsequent affine work.
- Geometry containment is inclusive. Touching is overlap. Zero-size boxes and
  zero-radius balls are valid. Reversed or nonfinite box endpoints and
  negative or nonfinite ball radii describe invalid shapes. Invalid shapes
  fail containment and intersection tests, return the input to
  `closestPoint`, and give infinite distance. Use finite point queries and
  valid shapes for center and size. Bounds or positions outside the float32
  range can produce infinite components. Box and ball distance measures the
  distance to the solid, so interior points have distance zero.
- Ray intersections return the closed forward interval in
  `origin + t * direction` units, clipped to `t >= 0`. A zero-direction ray
  acts as a point and returns `[0, 0]` when contained. `Plane::fromPointNormal`
  and `Plane::fromPoints` reject degenerate or nonfinite inputs. A ray already
  on a plane hits at `t = 0`. A parallel ray off the plane has no hit.
  Comparisons at geometric boundaries use floating-point precision. For
  approximate point-on-plane tests, pass a distance tolerance to `contains`.

## Examples

### UI hit testing and projection

```cpp
using namespace ladybyte::math;

const Rect button{{12, 24}, {140, 60}};
const bool hovered = button.contains({34, 41});
const auto projection = orthographicRH_ZO(0.0F, 800.0F, 600.0F, 0.0F, 0.0F, 1.0F);
```

### 2D object hierarchy

```cpp
using namespace ladybyte::math;

const Transform2D parent{{80, 40}, toRadians(Degrees{30}), {2, 1}};
const Transform2D child{{12, 4}, toRadians(Degrees{15})};
const Mat3 world = compose(parent, child);
const Vec2 origin = transformPoint(world, Vec2{});
```

### 3D camera and direction

```cpp
using namespace ladybyte::math;

const Vec3 eye{0, 2, 5};
const auto view = lookAtRH(eye, Vec3{}, Vec3::up());
const auto lens = perspectiveRH_ZO(toRadians(Degrees{60}), 16.0F / 9.0F, 0.1F, 100.0F);
if (view && lens) {
    const auto ndc = projectPoint(*lens * *view, Vec3{1, 0, 0});
}
```

## Implementation and dependency

The public types store Ladybyte components. Compiled operations convert
components explicitly at the private GLM boundary. CMake looks for the exact
GLM 1.0.3 CMake package and otherwise fetches a SHA-256-verified release archive
with upstream library compilation, tests and installation disabled. Set
`glm_DIR` to a matching package or `FETCHCONTENT_SOURCE_DIR_GLM` to a
pre-provisioned 1.0.3 source tree to configure offline. The installed package
includes the [GLM license notice](https://github.com/g-truc/glm/blob/1.0.3/copying.txt) under
`share/licenses/ladybyte`. GLM's headers and configuration are private to the
Math build.
