# ProgressBar

[ProgressBar](api:ui::ProgressBar) is a passive, determinate horizontal
indicator. Include `<ladybyte/ui.h>` and link `ladybyte::ui`.
Available in SDL native, Web, UIKit and experimental AppKit UI.

## Imperative C++

```cpp
auto& progress = panel.createElement<ui::ProgressBar>();
progress.setRange(0, 100, 1);
progress.setValue(35);
progress.setCss("width:200px;height:12px");
```

## Declarative C++ and LBX

With `ladybyte::ui::declarative` in scope, use
`ProgressBar().range({0, 100, 1}).bindValue(percent)`, where
`percent` is a `State<double>`. In an LBX component:

```cpp
inline auto DownloadProgress(State<double> percent) {
  return <Panel css="gap:8px">
    <Label bind:text={percent} />
    <ProgressBar range={ladybyte::ui::Range{0, 100, 1}}
      bind:value={percent} css="width:200px;height:12px" />
  </Panel>;
}
```

Update `percent.set(70)` on the UI thread when progress changes. For a
fixed fraction, use `<ProgressBar value={35.0} />` (in an LBX file).

## Behavior and constraints

The default range is 0–100 with a step of 1. Values clamp to the finite
bounds; range setters and value setters are silent. Fill represents
`(value - minimum) / (maximum - minimum)`. Negative minima are valid.
There is no indeterminate mode or user change event. At the minimum
(including the default value zero), the Web progress element has an
explicit zero value and shows an empty, determinate track. The Web renderer
uses an HTML progress element; UIKit projects a native UIProgressView
using a normalized fraction, including an explicit determinate zero. Its
appearance differs from native drawing; UIKit supports basic CSS and
device verification remains pending. See [Slider](Slider.md) for user input and
[Styles](Styles.md) for native CSS support.

AppKit uses a standard determinate NSProgressIndicator (including zero), with system-selected bar styling rather than a simulated Liquid Glass fill. CSS can change its outer surface/dimensions; bar tint remains system-owned. Apple runtime validation is pending.
