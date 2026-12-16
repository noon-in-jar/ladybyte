# Native abstraction and ownership

Application owns the windows by ID and shares the Core queue with producers.
Each Window owns one backend object. Native callbacks emit owning values
through the application sink while attached. On close the sink receives
surface destruction when appropriate and window destruction before native
resources are released. A standalone window can attach to a caller-owned queue or use the simpler
queue-free open and poll loop.

The native factory follows the build configuration. Linux may contain both
factories. Auto uses the runtime display session to order them. Headless bypasses
host selection. A Linux context opens each native connection on demand and owns
it until teardown. Surfaces own their window-specific resources and receive
events from the shared event stream.
The Waiter uses the Windows message pump and wake event, Cocoa’s run loop,
or Linux display readiness and a wake descriptor. Hosted builds use a
separate frame driver. Consumers use the Platform wait and frame registration
interfaces. Backend descriptors and surface objects stay private.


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
  Platform [label="Platform · ladybyte::platform"]; App -> Platform; Platform -> {Core Graphics};
}
```

## Open two windows under one owner

```{literalinclude} ../../../../examples/platform/multiple-windows.cpp
:language: cpp
```
