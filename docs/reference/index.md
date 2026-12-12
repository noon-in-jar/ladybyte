# Build and API reference

```{toctree}
api
```

## Configuration

| Setting | Effect |
| --- | --- |
| `BUILD_TESTING` | CTest option, on by default for a top-level build. Disable to skip Catch2. |
| `CMAKE_CXX_STANDARD` | Set to 23 in the project. The standard is required and extensions are disabled. |
| `LADYBYTE_VERSION` | Computed by CMake from Git metadata, not a user option. |

The `ladybyte` interface target links both archives. Build one archive with
`cmake --build build --target ladybyte-core` or substitute `ladybyte-ui`.
Run `cmake --build build --target ladybyte-version` to refresh metadata alone.
Rebuild Core afterwards to embed the new value.

There is no LadyByte command-line executable, runtime configuration file,
or rendering backend selector.
