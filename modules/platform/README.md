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

## Windows

Create and use windows on the main thread. A successful `createWindow()`
returns an ID for use with the owning context. `getWindow()` returns a borrowed
pointer or null for an unknown ID. Destroying a window also destroys its
descendants. Their IDs and pointers expire immediately. Context shutdown
releases all remaining windows before releasing SDL video.

Dimensions must be positive. Modal windows and popups require a live parent
in the same context. Popups use SDL's interactive popup menu role and cannot
be modal. Native support varies by video driver. If SDL rejects a request,
creation returns `WindowCreationFailed` with the SDL error message.

`isVisible()` reports whether SDL marks the window as hidden. It does not
test whether another window obscures it.

## Window tests

With `BUILD_TESTING=ON`, run the automated platform suite from the repository root
(replace `build` with your configured build directory).

```sh
cmake --build build --target ladybyte-platform-tests
ctest --test-dir build -R '^platform\.' --output-on-failure
```

These tests use SDL's dummy driver. To check native window behavior on a desktop,
run the separate visual target with the default video driver.

```sh
cmake --build build --target check-window-visual
```

Watch for these changes over about twelve seconds.

1. A blue 480 × 320 window turns green and grows to 760 × 360. Its title
   changes to match the color and size.
2. A borderless amber rectangle appears, disappears for one second, and returns.
   It closes automatically.
3. Close the window titled "Ladybyte | Close this parent". Its child should
   close with it. After four seconds the test requests closure automatically.

Escape or closing a window (except the parent in step 3) skips the current case. The checks assert SDL's
reported size and visibility. Inspect the colors, decorations and title changes
visually. A window manager that forces tiling may override the requested sizes.

On Hyprland with SDL 3.4.22 the Wayland driver kept the original size during
the resize check, even after synchronization. To compare with X11 when
XWayland is available, run
`SDL_VIDEO_DRIVER=x11 cmake --build build --target check-window-visual`.

## Closing windows

On the main thread, call `processWindowCloseRequests()` once per frame on each
context before polling SDL events. It pumps native events, consumes close
requests for its own windows and leaves other events (including application
quit) for the application. Continue draining other events in your event loop.

```cpp
// Request closure from application code, or use the native close button.
if (auto* window = context.getWindow(id)) {
  window->requestClose();
}
context.processWindowCloseRequests();
```

A request is deferred until processing. Closing a parent releases all descendants
before the parent, including hidden windows. Closing a child leaves its parent
and siblings open. Reacquire borrowed pointers after processing. Use
`destroyWindow(id)` for immediate removal.
