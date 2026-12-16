# Android / NativeActivity

Use the Android NDK CMake toolchain. The repository’s cross-build uses
arm64-v8a with API 26; the hosted driver uses Choreographer on API 24+.
CMake links Android’s native library. Enable native windowing and select
Android or Automatic. Create and drive the application on the activity’s
Looper thread.

In exclusive NativeActivity mode, pass `ANativeActivity*` before window and
input callbacks arrive. Leave `host` empty and ensure the activity’s
`instance` is unused. The adapter temporarily takes callback slots and
restores them during teardown. Retain the C++ application in host-controlled
storage for the registration and close it before host resources disappear.
Native callbacks supply suspension, background, memory warnings, input queue
and surface recreation. Use `run(Execution::host, update)` or step from a
host-owned nonblocking callback.

```cpp
// In the NativeActivity integration, with the activity Looper current.
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Android,
                                    .activity = activity};
```

A host can instead pass `ANativeWindow*` as `host`, omitting `activity`.
Platform acquires a reference. Supply lifecycle and input integration,
close before the native destruction callback returns and reopen on the next
creation callback. Bare surfaces use pixel dimensions while activity mode
reports logical sizing from density. The activity path translates touch
and hardware keys. An IME text editor bridge is absent. Software presentation
locks the native buffer and checks supported formats. Multiple windows and
runtime desktop controls are host-constrained.

If open fails, check the Looper and whether the activity’s instance slot
is occupied. If frames stop drawing during host transitions, check surface
availability and generation before submission.
