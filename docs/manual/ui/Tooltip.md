# Tooltip

The APIs on this page describe native UI; they are not yet implemented by the Web backend.

Wrap the owner in a [Tooltip](api:ui::Tooltip) panel. Hover or keyboard
focus starts the show delay. Leaving both starts the hide delay. A press
cancels the hint. Detachment cancels scheduled work.

```cpp
using namespace std::chrono_literals;
auto& tip = panel.createElement<ui::Tooltip>();
tip.setDelay(300ms);
tip.setHideDelay(50ms);
tip.createElement<ui::Button>("Save");
auto& content = tip.createElement<ui::TooltipContent>();
content.createElement<ui::Label>("Ctrl + S");
```

`delay` defaults to 500 ms and `hideDelay` to zero. Positive delays
require the host's deferred UI-thread `Context::schedule` callback.
Without it delayed showing is skipped and hiding is immediate.

## TooltipContent

[TooltipContent](api:ui::TooltipContent) is a direct child of the wrapper.
It inherits [Portal](Portal.md) positioning and ordering. The default
anchor is the wrapper and placement is Top. It starts hidden, noninteractive
and pointer pass-through. Keep these input defaults for hints. Inspect
`showing()` for the current visibility.

```cpp
<Tooltip delay={300ms} hideDelay={50ms}>
  <Button>Help</Button>
  <TooltipContent placement={Placement::Right} destination="hints">
    <Label>Open the manual</Label>
  </TooltipContent>
</Tooltip>
```
