# Ladybyte CSS

**This module was written using AI.** Human review is required before
submission. See [AGENTS.md](AGENTS.md) for contributor guidance.

Link `ladybyte::css` and include `<ladybyte/css.h>`. The C++23 library has
no third-party dependencies. It parses CSS and a limited brace-based SCSS
subset into the same owned tree. It does not apply styles to Ladybyte UI.

- [Manual and syntax limits](../../docs/manual/css/Stylesheet.md)
- [CSS Syntax Level 3](https://www.w3.org/TR/css-syntax-3/)
- [Sass variables](https://sass-lang.com/documentation/variables/),
  [nesting](https://sass-lang.com/documentation/style-rules/) and
  [parent selectors](https://sass-lang.com/documentation/style-rules/parent-selector/)

## Build

From the repository root, build just the library with CMake 4 or later.

```sh
cmake -S modules/css -B build/css-only -DBUILD_TESTING=OFF
cmake --build build/css-only
```

Tests use the project's Catch2 3 setup. CMake fetches Catch2 if missing.

```sh
cmake -S modules/css -B build/css-tests -DBUILD_TESTING=ON
cmake --build build/css-tests
ctest --test-dir build/css-tests --output-on-failure
```
