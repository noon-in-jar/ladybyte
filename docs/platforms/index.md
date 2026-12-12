# Platform support

The current CMake files build the same Core and UI sources on every host.
There is no declared platform support matrix or platform abstraction.
A successful console build only verifies that toolchain and configuration.

| Target | Current scope |
| --- | --- |
| macOS | The console example builds with AppleClang 21. No app bundle target. |
| Linux | The documentation workflow compiles the example on Ubuntu. No window system integration. |
| Windows | The smoke test checks `_MSVC_LANG` on MSVC. No native window backend. |
| Web | No browser entry point or web packaging configuration. |
| Android | No application project or device lifecycle integration. |
| iOS | No application target or deployment configuration. |

For a new port, report the OS, compiler, CMake generator and
[smoke test results](../contributing/index.md) separately from any graphics tests.
