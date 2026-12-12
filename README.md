![LadyByte — Tiny bug. Big worlds.](branding/banner.svg)

# LadyByte

[Ladybook — The official LadyByte documentation](docs/index.md) · [Build locally](docs/README.md)

LadyByte is a collection of C++23 static libraries. Core exposes the build
version and UI is a placeholder. Link either CMake target individually or use
`ladybyte` to link both.

| Module | CMake target | Archive on macOS and Linux |
| --- | --- | --- |
| <img src="branding/modules/core.svg" width="32" alt=""> Core | `ladybyte-core` | `libladybyte-core.a` |
| <img src="branding/modules/ui.svg" width="32" alt=""> UI | `ladybyte-ui` | `libladybyte-ui.a` |

In future API documentation, the [module icons](branding/modules/) beside
each function will show which modules it uses.

Include `<ladybyte.h>` for all modules or a single header such as
`<ladybyte/core.h>`. Call `ladybyte::core::version()` to read the version
of the linked Core library.

## Build and test

Use CMake 3.24 or newer and a C++23 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

CMake looks for Catch2 3 locally, then uses Git to fetch v3.8.1 if needed.
Pass `-DBUILD_TESTING=OFF` at configure time to build only the libraries.

## Version

CMake prints the version during configuration and refreshes
`build/version.txt` on each build. A clean checkout of tag `0.1.0` yields
`0.1.0`. Later commits yield `0.1.0-main` on the main branch or
`0.1.0-a1b2c3d` with a detached HEAD. Before the first release tag,
the base version is `0.0.0`.

Staged or unstaged changes to tracked files append `+dirty`.
Untracked files are ignored.

## License

[MIT](LICENSE) © 2026 Noon in Jar
