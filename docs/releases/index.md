# Releases and roadmap

## Read a build version

The nearest reachable matching numeric tag supplies the base version,
or `0.0.0` before the first tag. At the tagged commit the version is the tag.
Later builds append the branch or, for detached HEAD, the short commit hash.
Changes to tracked files append `+dirty`. Untracked files are ignored.
Without Git metadata the build falls back to `0.0.0`.

## Unreleased changes

- App adds native windows and mobile and browser surface integration.
- Core exposes the compiled version. Optional UI adds software drawing, text, images and retained widgets.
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
for the capabilities below.
```

| Goal | Capabilities needed |
| --- | --- |
| Interactive window | Runtime lifecycle and Input events |
| First 2D game | Mathematics, Graphics backend selection, shapes, sprite drawing and a 2D scene |
| Load assets and play sound | Resources and virtual filesystem, Audio playback and lifetime management |
| First 3D scene | 3D transforms, camera and supported rendering path |
| Interactive tools | UI controls and Scripting integration |

```{warning}
There is currently no rendering backend. Opening a window does not create a graphics context.
```

## Print the version reported by the linked library

```{literalinclude} ../getting-started/example/main.cpp
:language: cpp
```
