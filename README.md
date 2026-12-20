# Ladybyte

## Development Philosophy

Ladybyte follows a human-driven development philosophy,
prioritizing technical understanding, correctness,
simplicity, and long-term maintainability.

All contributions are expected to follow the
[Development Principles](DEVELOPMENT.md).

## Linking Ladybyte

With Ladybyte checked out in `external/ladybyte`, link all modules through
a single CMake target.

```cmake
add_subdirectory(external/ladybyte)
target_link_libraries(my_app PRIVATE ladybyte::ladybyte)
```

You can also link individual modules.

- [Core](modules/core/README.md) provides `ladybyte::core`.
- [CSS](modules/css/README.md) provides `ladybyte::css` for standalone CSS and limited SCSS parsing.
- [Platform](modules/platform/README.md) provides `ladybyte::platform`.
- [Graphics](modules/graphics/README.md) provides `ladybyte::graphics` for SDL3 window surfaces.
- [Text](docs/ui.md) provides `ladybyte::text` for UTF-8 layout.
- [UI](docs/ui.md) provides `ladybyte::ui` for window-independent widgets.
- [LBX](modules/lbx/README.md) provides the optional C++23 markup compiler `lbxc`.
- [Application](docs/ui.md) provides `ladybyte::application` for event-driven windows.

The aggregate build needs pkg-config and development packages for PangoCairo
(Pango 1.50 or newer), Cairo and HarfBuzz. See the [desktop example](modules/application/examples/desktop.cc).

## Testing

CTest enables tests by default. With `BUILD_TESTING=ON`, CMake looks for
Catch2 3 and fetches v3.8.1 from GitHub if missing. Set `BUILD_TESTING=OFF`
to skip Catch2 and all tests.

```sh
cmake -S . -B build-tests -DBUILD_TESTING=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Module tests link privately to `Catch2::Catch2WithMain` and register cases
with `catch_discover_tests`. The platform and graphics tests use SDL3's dummy
video driver and can run without a display.

## Documentation

The [documentation guide](docs/README.md) covers the Reference Manual, Cookbook,
generated C++ API Reference, local preview and GitHub Pages deployment.

```sh
npm ci --prefix docs
cmake -S docs -B build-docs
cmake --build build-docs --target docs
npm run preview --prefix docs
```
