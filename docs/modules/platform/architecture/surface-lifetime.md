# Native surfaces and submission

Window lifetime tracks the owned wrapper; presentation tracks drawable
availability. Android activity integration can recreate a surface inside the
same managed window. Destruction clears availability. A later creation raises
the generation counter so clients can rebuild buffers. A window ID is scoped
to one Application and does not identify a persistent native surface.

The common presentation path validates top-left pixel storage and forwards a
packed premultiplied frame, converting when needed. The backend may copy to
owned storage, native images or shared-memory slots. The original bytes
remain owned by the caller.


```{graphviz}
:alt: A window can lose and recreate its presentation surface without closing.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Missing -> Available [label="SurfaceCreated"];
  Available -> Missing [label="SurfaceDestroyed"];
  Available -> Available [label="resize"];
  {Available Missing} -> Closed [label="WindowDestroyed"];
}
```

```{graphviz}
:alt: Client coordinates map to framebuffer pixels through scale. Desktop position is independent.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  "Desktop position" -> "Logical client units" [label="client origin"];
  "Logical client units" -> "Framebuffer pixels" [label="scale X / Y"];
  "Framebuffer pixels" -> "Top-down rows" [label="byte stride"];
}
```

## Track a drawable generation

Run this check once per frame. A changed generation signals that size-dependent resources should be rebuilt.

```cpp
if (const auto *state = app.window(id); state && state->is_surface_available()) {
    if (generation != state->surfaceGeneration) {
        pixels.resize(static_cast<std::size_t>(state->pixelWidth) * state->pixelHeight);
        generation = state->surfaceGeneration;
    }
}
```
