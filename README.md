# Ladybyte

## Development Philosophy

Ladybyte follows a human-driven development philosophy,
prioritizing technical understanding, correctness,
simplicity, and long-term maintainability.

All contributions are expected to follow the
[Development Principles](DEVELOPMENT.md).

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
with `catch_discover_tests`. The platform tests use SDL3's dummy video driver
and can run without a display.
