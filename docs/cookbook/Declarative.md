# Build a reactive desktop and game HUD

Use the [desktop prerequisites](Desktop.md) and build the second example
from the repository root.

```sh
cmake -S . -B build
cmake --build build --target ladybyte-declarative
./build/modules/application/ladybyte-declarative
```

## Compose a desktop interface

Choose **File → New** to prepend a keyed document. Select a document
to update the greeting. Increment the counter and choose **View → Toggle
toolbar**. The content panel has a stable key so the counter survives
the change in position. **File → Close all** removes the document buttons.

The listing comes from `modules/application/examples/declarative.cc`.
The application supplies the update point for the [reactive tree](../manual/ui/Declarative.md).

<!-- declarative -->

## Drive a HUD without a window

Link this program with `ladybyte::ui`. Two changes before the frame
produce one text update. The reference checks the mounted label and the
canvas records the frame for the host to consume.

```cpp
#include <ladybyte/ui/declarative.h>

int main() {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  context.resize({640, 480});
  State<int> health{100};
  ElementRef<ui::Label> status;
  setContent(context, Panel(Label().ref(status).bindText(health, [](int hp) {
    return "HP " + std::to_string(hp);
  })));

  health.set(90);
  health.set(80);
  context.update();
  graphics::DisplayList frame;
  graphics::Canvas canvas(frame);
  if (context.needsRedraw()) context.paint(canvas);
  if (!status.get() || status.get()->text() != "HP 80") return 1;
  unmount(context);
  return status.get() ? 1 : 0;
}
```
