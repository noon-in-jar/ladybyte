# Event pipeline and thread ownership

Context drives desktop thread queues and shared display connections. Native
handlers normalize directly into the owning Platform variant. The session
queue stamps publications and retains window IDs independently of native
handles. Manual and callback consumers apply window state after dequeue.
See the [Context event loop](../guide/event-loop.md) for this low-level path.

The App pipeline adds higher-level lifecycle, recovery and policy.

Native callbacks translate events on the UI thread. Worker producers can
share the queue. The queue establishes publication sequence and wakes waiting
frames. Frame takes an owning batch and synchronizes window and lifecycle
state before input state and callbacks. Synthetic recovery is delivered
directly after the triggering event. Deferred native close policy is applied
after dispatch.


```{graphviz}
:alt: Native and worker publications are queued, then synchronized and routed.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  {Native Worker} -> Queue -> Batch -> State -> Input -> Dispatch -> "Close policy";
  Input -> "Recovery events"; "Recovery events" -> Dispatch [label="after trigger"];
}
```

```{graphviz}
:alt: Filter, UI, Application and Game stages in priority order.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Filter -> UI -> Application -> Game;
}
```

```{graphviz}
:alt: The shared queue crosses the thread boundary. The owner performs all state and callback work.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  subgraph cluster_producer { label="Worker"; Worker [label="Produce owned events"]; }
  subgraph cluster_ui { label="Main UI thread"; Native -> Frame; Frame -> "State and callbacks"; }
  Worker -> Queue; Native -> Queue; Queue -> Frame;
}
```

## Inspect incoming event metadata

The listener runs on the application thread after the frame drains its event batch.

```cpp
using namespace ladybyte::app;
auto trace = app.events().subscribe([](const Event &event) {
    std::cout << event.metadata.sequence << " on window "
              << event.metadata.window.value << '\n';
});
```
