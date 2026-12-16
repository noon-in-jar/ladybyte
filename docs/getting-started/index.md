# Getting started

Install Git, CMake 3.24 or newer (including 4.x), and a compiler with C++23 support.
Check the [window dependencies](../platforms/index.md) or disable them with `-DLADYBYTE_WINDOWING=OFF`.
From the repository root, build the static libraries without downloading test dependencies.

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build
cat build/version.txt
```

On Windows use `type build\version.txt`. With a multi-configuration generator
add `--config Release` to the build command to select Release.

## Link your application

The [console example](../tutorials/index.md) builds the checkout as a subdirectory.

```{literalinclude} example/CMakeLists.txt
:language: cmake
```

For your own application, replace `../../..` with the path from your CMake
file to the LadyByte checkout. Keep a separate binary directory such as
`ladybyte-build`. The linked target supplies both the public include path
and the C++23 requirement. For a standalone Core installation, run
`cmake --install build --prefix <prefix>` and add that prefix to
`CMAKE_PREFIX_PATH`. Use `find_package(ladybyte CONFIG REQUIRED)` and link
`ladybyte::core`. The package also provides Graphics and optional Math. For Platform,
see [source dependency setup](../modules/platform/getting-started.md).

```{tip}
Link `ladybyte::core` alone if you only need version information.
```
