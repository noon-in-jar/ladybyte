# Your first native application

Use a console program to check that the headers and linked library agree.
The umbrella header exposes {cpp:func}`ladybyte::core::version`.
Pass the returned string directly to the standard output function.

```{literalinclude} ../getting-started/example/main.cpp
:language: cpp
```

From the repository root run the following with a single-configuration generator.

```sh
cmake -S docs/getting-started/example -B build/first
cmake --build build/first
./build/first/first_app
```

For Visual Studio build with `--config Release` and run
`build\first\Release\first_app.exe`. Compare the output with
`build/first/ladybyte-build/version.txt`. If they differ, rebuild and
check that you ran the executable from the same configuration.

```{admonition} Planned · First window and game
:class: planned

The console example needs no display. A window, input loop and renderer
are still [roadmap items](../releases/index.md).
```
