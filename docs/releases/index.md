# Releases and roadmap

## Read a build version

The nearest reachable matching numeric tag supplies the base version,
or `0.0.0` before the first tag. At the tagged commit the version is the tag.
Later builds append the branch or, for detached HEAD, the short commit hash.
Changes to tracked files append `+dirty`. Untracked files are ignored.
Without Git metadata the build falls back to `0.0.0`.

## Unreleased changes

- Core exposes the compiled version. The UI archive contains no public operations.
- Ladybook adds a generated C++ reference and a compiled CMake example.

## Migration checks

When updating a checkout, reconfigure and rebuild both the library and your
application. Check the [target names](../modules/index.md) and run the
[console example](../tutorials/index.md) before diagnosing version mismatches.
Record breaking changes here with the affected versions and replacement steps.

## Development roadmap

```{admonition} Planned capabilities
:class: planned

These are goals for future documentation. They have no committed release dates
or available CMake targets beyond the existing UI placeholder.
```

| Goal | Capabilities needed |
| --- | --- |
| First native window | Platform window creation, Runtime lifecycle, Input events and shutdown |
| First 2D game | Mathematics, Graphics backend selection, shapes, sprite drawing and a 2D scene |
| Load assets and play sound | Resources and virtual filesystem, Audio playback and lifetime management |
| First 3D scene | 3D transforms, camera and supported rendering path |
| Interactive tools | UI controls and Scripting integration |

```{warning}
There is currently no rendering backend. A successful library build cannot
open a window or draw a frame through LadyByte.
```
