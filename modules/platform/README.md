# Platform context

Use `ladybyte::platform::ContextManager` from `<ladybyte/platform.h>` on the main
thread, including initialization, shutdown, and destruction.

`initialize()` defaults to SDL3 and returns a result with an owned error message
on failure. A second initialization returns `AlreadyInitialized` and leaves the
current context intact. After `shutdown()`, initialization can be retried.

`getContext()` returns a borrowed pointer or null before initialization and
after shutdown. The pointer expires when the manager shuts down or is destroyed.

Each initialized manager holds one [SDL video subsystem reference](https://wiki.libsdl.org/SDL3/SDL_Init).
Shutdown and destruction release that reference. The manager leaves process-wide
`SDL_Quit()` to the application after all SDL users have finished.
