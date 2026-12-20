# Ladybyte XML

**This code was written using AI**, including the compiler, UI extensions,
example, tests and documentation. Human review is required before submission.

Enable `LADYBYTE_BUILD_LBX` in the root build to build the compiler, UI
integration tests and [desktop editor](../../examples/lbx_desktop).
The standalone build needs CMake 4 and a C++23 compiler. It has no graphics
dependencies.

```sh
cmake -S modules/lbx -B build-lbx -DBUILD_TESTING=OFF
cmake --build build-lbx
cmake --install build-lbx --prefix "$PWD/build-lbx/install"
build-lbx/lbxc examples/lbx_desktop/editor.lbx --check
```

[Language and restrictions](../../docs/manual/lbx/Language.md) ·
[Cookbook](../../docs/cookbook/LbxDesktop.md) ·
[Compiler interface](include/ladybyte/lbx/compiler.h)

The scanner skips C++ literals, comments and logical directive lines. The
parser switches between opaque C++ regions and an owned markup tree. The
generator emits ordinary expressions. Dependency discovery is separate from
translation. Each output depends only on its own input and the host tool.
CMake exposes generated headers in a public file set and uses native
compilation dependencies for consumers.

Implementation references include the C++ draft sections on
[string literals](https://eel.is/c++draft/lex.string) and
[aggregate initialization](https://eel.is/c++draft/dcl.init.aggr),
[GCC header search](https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html)
and [CMake custom commands](https://cmake.org/cmake/help/latest/command/add_custom_command.html).
