# Logging

Link `ladybyte::core` and initialize logging once at application startup.
The default handle writes application diagnostics. Framework code uses
`getLogger("Ladybyte")`.

```cpp
#include <ladybyte/core/io/logging.h>

int main() {
    using namespace ladybyte::core::io::logging;
    if (!initializeLogging())
        return 1;

    auto app = getLogger();
    app.info("Starting");
    app.info("Loaded {} textures in {:.1f} ms", 8, 3.25);
    auto audio = createLogger("Audio");
    audio.setLevel(LogLevel::Warning);
    getLogger("Audio").warning("Underrun on channel {}", 2);
    app.log(LogLevel::Info, "Ready");
    app.flush();
    shutdownLogging();
}
```

Severity increases from `Trace` through `Debug`, `Info`, `Warning`, `Error`
and `Critical`. The corresponding methods are `trace`, `debug`, `info`,
`warning`, `error` and `critical`. Set the threshold to `Off` to silence a
logger. Core defaults to Trace in debug builds and Info with `NDEBUG`.

Use C++ standard format strings with the convenience methods. For runtime
text including literal braces, use `app.log(LogLevel::Info, text)`.
Disabled levels skip formatting. Arguments are still evaluated, so check
`app.enabled(LogLevel::Debug)` before computing expensive values.

## Output

The console shows `[HH:MM:SS.mmm] [Logger] [Level] Message` with color
where supported. Error and critical messages automatically flush their
logger. Neither changes control flow. Use `flush()` for earlier delivery.

Pass defaults at startup and a complete override when creating a logger.
This example sends graphics diagnostics only to an append-only file,
including the source file and line.

```cpp
using namespace ladybyte::core::io::logging;
if (initializeLogging({.level = LogLevel::Info})) {
    auto graphics = createLogger("Graphics", {
        .level = LogLevel::Debug, .console = false,
        .file = "graphics.log", .showSource = true
    });
    if (graphics)
        graphics.debug("Frame {}", 42);
    shutdownLogging();
}
```

Use a writable path on native platforms. Android sends console messages
to Logcat. Web uses plain standard output and rejects file configuration.
Each logger flushes its own output. Use a single named logger when ordering
writes to one file matters.

## Lifetime and concurrency

Initialization returns false on setup failure and can be retried. Repeated
initialization keeps the first successful configuration. Creation returns
the existing handle for a repeated name. Missing lookups, empty names and
failed creation return empty handles. Test a handle with `if (logger)`.

Threads can share handles, log, flush and change thresholds concurrently.
Registration, lookup, startup and shutdown are serialized. Shutdown is
idempotent. Writes already in progress may finish after shutdown returns.
Join workers first when final output must be complete. Before initialization
and after shutdown handles are inert. Acquire new handles after restart.

Logging is synchronous and best effort. Formatting or output failures can
lose messages. Logging may allocate and is unsuitable for allocator hooks
and signal handlers.
