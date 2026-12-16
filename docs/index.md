# Ladybook

```{container} hero
The official LadyByte documentation

**Tiny bug. Big worlds.**
```

LadyByte is a C++23 framework for native applications and games in early development.
Create native windows and query the Core build version. Build {ref}`application interfaces <ui-api>` with the optional UI module.

## Start here

- [Build LadyByte](getting-started/index.md) and link a CMake project.
- [Write a native console app](tutorials/index.md) that prints the linked version.
- [Open a window](modules/platform/getting-started.md) or explore the [game development roadmap](releases/index.md).

## Explore the engine

Compare [modules](modules/index.md) and [Platform compatibility](modules/platform/compatibility.md),
look up the [public API](reference/api.md), or trace the [build dependencies](architecture/index.md).
Read the [contribution guide](contributing/index.md) before changing an interface.

[LadyByte on GitHub](https://github.com/noon-in-jar/ladybyte) · MIT

## Check the version linked into an application

```{literalinclude} getting-started/example/main.cpp
:language: cpp
```

```{toctree}
:hidden:
:maxdepth: 2

getting-started/index
tutorials/index
modules/index
platforms/index
reference/index
architecture/index
contributing/index
releases/index
```
