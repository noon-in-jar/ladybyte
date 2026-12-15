# Native abstraction and ownership

Application owns the windows by ID and shares the Core queue with producers.
Each Window owns one backend object. Native callbacks emit owning values
through the application sink while attached. On close the sink receives
surface destruction when appropriate and window destruction before native
resources are released. Standalone Window bypasses that sink and exposes
open, poll, close and presentation directly.

The native factory follows the build configuration. Linux may contain both
factories; Automatic attempts Wayland then X11. Headless bypasses host selection.
The Waiter uses the Windows message pump and wake event, Cocoa’s run loop,
or Linux display readiness and a wake descriptor. Hosted builds use a
separate frame driver. These interfaces are implementation details.


```{graphviz}
:alt: Application owns multiple Window objects, each owning one backend surface.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  App -> {Window1 Window2}; Window1 -> Surface1; Window2 -> Surface2;
  App -> Queue; {Surface1 Surface2} -> Queue [label="publish"];
}
```

## Module dependencies

```{module-badge} platform
```

```{graphviz}
:alt: Platform links Core and Graphics.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Platform [label="Platform · ladybyte::platform"]; Platform -> {Core Graphics};
}
```

## Open two windows under one owner

```{literalinclude} ../../../../examples/platform/multiple-windows.cpp
:language: cpp
```
