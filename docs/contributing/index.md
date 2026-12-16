# Contributing

Start with the [build prerequisites](../getting-started/index.md).
Follow the existing four-space indentation and nested module namespaces.
Keep declarations in `modules/<name>/include/ladybyte/` and definitions in
`modules/<name>/src/`. Register the module with `ladybyte_module` in its
CMakeLists.txt and add its subdirectory to the root build. Update
`modules/include/ladybyte.h` and the public include paths in `docs/Doxyfile`. Keep generated headers private.

## Run the tests

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Install Catch2 3 locally for offline builds. Otherwise CMake fetches v3.8.1
using Git. The smoke tests check language mode and a nonempty version.

```{literalinclude} ../../tests/integration/core/test_smoke.cpp
:language: cpp
:start-at: TEST_CASE("Core
```

## Write for Ladybook

Edit MyST Markdown alongside code changes. Add each page to its parent's
toctree. Include compiled source with `literalinclude` and link functions
with Sphinx's C++ domain. Use `note` for context, `tip` for shortcuts,
`warning` for hazards and a custom `admonition` with class `planned` for
unavailable features. Run the strict build described in `docs/README.md`.

## Public header standard

- Start with `@brief` describing the observable result. Use `@ingroup`
  for an existing Doxygen group and `@since` for a verified release.
- Give each parameter a `@param` with direction, units, valid range and
  nullability where relevant. Describe template arguments with `@tparam`.
- For non-void results, use `@return` to describe values and failures.
  Identify the owner, borrowing period, invalidation and cleanup obligations.
- Use `@note` for thread affinity, synchronization requirements and other
  constraints. Use `@warning` for unsafe misuse and `@see` for related APIs.
  State only contracts the implementation supports.

Require comments on new public declarations during review. Existing gaps
remain visible through `EXTRACT_ALL`. To audit locally from `docs/` after
a build, run the following without changing CI.

```sh
(cat Doxyfile; printf '\nEXTRACT_ALL = NO\nWARN_IF_UNDOCUMENTED = YES\nOUTPUT_DIRECTORY = _build/audit\n') | doxygen -
```

Once the backlog is clear, switch those extraction and warning settings
in the main configuration and fail CI on undocumented declarations.

## Checking the Core package

Core privately links compiled spdlog. CMake prefers an existing
`spdlog::spdlog`, then a compatible config package (1.12 or newer in
the 1.x series). Otherwise FetchContent checks out the official v1.17.0
release in the build tree. Reconfigure the same tree to reuse the checkout.
The fallback installs its package and the spdlog and bundled fmt license
notices alongside standalone Core. With an external package, keep its
matching binaries, package metadata and licenses available downstream.
The static export resolves the dependency for linking only.

Run this from the checkout to exercise automatic download and consumption.

```sh
cmake -S . -B build/package -DLADYBYTE_WINDOWING=OFF -DBUILD_TESTING=OFF -DCMAKE_DISABLE_FIND_PACKAGE_spdlog=ON
cmake --build build/package
cmake --install build/package --prefix "$PWD/build/prefix"
cmake -S tests/consumer/core -B build/consumer -DCMAKE_PREFIX_PATH="$PWD/build/prefix"
cmake --build build/consumer
./build/consumer/consumer
```

Repeat in fresh directories with the disable flag omitted and a dependency
prefix on `CMAKE_PREFIX_PATH` to exercise installed discovery. The consumer
prints `Hello 42`. Use an exception-enabled standard library with C++23
formatting support for each target, including cross builds.

```{toctree}
:maxdepth: 1

module-documentation
```
