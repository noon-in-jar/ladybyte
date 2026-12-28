# ProgressBar

[ProgressBar](api:ui::ProgressBar) is a passive progress indicator with explicit unknown mode. Include `<ladybyte/ui.h>` and link `ladybyte::ui`.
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
The default is determinate; there is no user change event. Set
`setIndeterminate(true)` to indicate work with unknown completion, and
`setIndeterminate(false)` to restore the current retained value. Range
and value assignments remain silent and do not change the mode. In
declarative C++ use `.indeterminate(true)` or
`.bindIndeterminate(unknown)` with a `State<bool>`. In LBX use
`<ProgressBar bind:value={percent} indeterminate={unknown.get()}/>`.
`ProgressBar:indeterminate` matches only explicit unknown progress.

At the minimum (including default zero), the HTML progress element has
an explicit zero value. Unknown mode removes that attribute until
cleared. SDL uses a travelling segment with the existing UI animation
deadline; hidden or detached controls stop renewing frame requests.
UIKit shows a native UIActivityIndicatorView for unknown progress and
a native UIProgressView for determinate progress, keeping one accessible
wrapper. Native Apple device verification remains pending. See [Slider](Slider.md) for user input and
[Styles](Styles.md) for native CSS support.

AppKit uses a standard NSProgressIndicator in determinate or indeterminate mode, with system-selected bar styling rather than a simulated Liquid Glass fill. CSS can change its outer surface/dimensions; bar tint remains system-owned. Apple runtime validation is pending.
