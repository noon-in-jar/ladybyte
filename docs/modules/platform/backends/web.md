# Web / Emscripten

Configure using `emcmake cmake -S . -B build/web -DBUILD_TESTING=OFF`.
CI compiles with Emscripten 4.0.10. Supply HTML packaging with an existing
canvas. Select Web or Automatic and keep the canvas and C++ application
alive throughout the animation callback registration. Use
`Execution::host` or step from a browser frame callback. The browser
main thread must yield between callbacks.

```html
<canvas id="canvas" tabindex="0"></canvas>
```

```cpp
ladybyte::app::WindowConfig config{.backend = ladybyte::app::WindowBackend::Web,
                                    .canvas = "#canvas",
                                    .fullscreenOnPress = true};
```

The document title and backing size are initialized at open. Canvas
visibility, backing pixel resize and device pixel ratio are reported by
browser callbacks. Inspect logical versus backing dimensions before
converting pointer coordinates. Canvas and text-control callbacks deliver
keyboard, pointer, touch, committed text and composition. Use
`keyboardVisible` to request text focus. Set fullscreen or pointer lock
options before open to request the action during a user gesture. Browser
policy can reject it. Presentation writes pixels via the canvas 2D
context. A missing canvas or context can make presentation unavailable.
Check selector validity, DOM timing, iframe permissions and user activation.
