# Element

Abstract node for measurement, arrangement, painting and input. A [Panel](Panel.md) owns children. Use the borrowed parent only while attached.

## Example

```cpp
ui::Label label("Name");
ui::Element& node = label;
node.setPadding({4, 2, 4, 2});
node.setBackground({235, 240, 250});
node.setEnabled(false);
node.setVisible(true);
text::TextLayoutEngine engine;
node.measure({}, engine);
node.arrange({0, 0, 120, 40});
auto bounds = node.bounds();
```

## Behavior and constraints

Measurement stores desired size. Arrangement sets final bounds. Override measureContent in a custom element. The base is noninteractive and does not consume events. Hide or disable to clear input targets. Invalidate layout for geometry changes and paint for visual changes.

[API Reference · ui::Element](api:ui::Element)
