# Multiple windows and close cancellation

Run without arguments for two synthetic close requests. On a desktop pass `--native` and close Document twice. The first request is prevented where supported and the second shuts down the application. Palette can close independently.

```{literalinclude} ../../../../examples/platform/multiple-windows.cpp
:language: cpp
```
