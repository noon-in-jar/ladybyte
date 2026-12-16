# iOS / UIKit

Configure with an Xcode SDK and target iOS 13 or the SDK’s higher minimum.
Use `-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator` for a simulator
cross-build. CMake uses Objective-C++ with ARC and links UIKit, Foundation,
CoreGraphics and QuartzCore. The app supplies packaging and a scene delegate.

Pass the scene on the UIKit main thread. Retain the C++ Application for the
scene lifetime and shut it down when disconnecting. Use the hosted display
link or a nonblocking host-driven frame. UIKit sends scene activation,
application background and foreground, and memory events. The adapter
creates a UIWindow and view, with show/hide actions. The scene determines
actual dimensions, scale, and available safe area.

```objective-c++
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::UIKit,
                                    .host = (__bridge void *)windowScene};
```

Touch uses view coordinates in points. Hardware key events and UIKeyInput
commits are available. Full marked-text editing is absent. Request a
keyboard through the managed window once the view can become first
responder. Present using framebuffer pixels; the adapter assigns a
CoreGraphics image to the layer. If open fails, check the real
`UIWindowScene` pointer and main-thread context. If text is missing,
check scene activation and first-responder status.
