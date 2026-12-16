# State transitions and frame order

Application phase changes when lifecycle events route. A separate native
window map and dispatched state map let callbacks see updated state before
delivery. Focus and application background events also affect input
recovery. Each frame snapshots held controls before processing transitions.
The first press and release of the same key can both be visible in one frame.


```{graphviz}
:alt: Application transitions from construction through startup and shutdown.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Uninitialized -> Initializing [label="start"];
  Initializing -> Running [label="startup event"];
  Running -> Suspended [label="suspend"]; Suspended -> Running [label="resume"];
  {Initializing Running Suspended} -> Stopping [label="quit"];
  Stopping -> Terminated;
}
```

```{graphviz}
:alt: Standalone and managed windows can open, poll and close.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Closed -> Open [label="open"];
  Open -> Open [label="poll"];
  Open -> Closed [label="close or failed poll"];
}
```

```{graphviz}
:alt: Held input is copied at frame start, then input transitions and loss update the snapshot.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Held -> "Frame-start copy"; "Frame-start copy" -> "Clear transitions";
  "Clear transitions" -> "Apply input events" -> "Updated held set";
  "Apply input events" -> "Recovery releases" [label="loss"];
}
```

```{graphviz}
:alt: A frame resets input, pumps, optionally waits, routes a batch, runs due work and updates.

digraph {
  graph [bgcolor="transparent", rankdir=LR];
  node [shape=box, style=filled, fillcolor="#f4eaff", color="#714da5", fontcolor="#231637"];
  edge [color="#916cba", fontcolor="#916cba"];
  Reset -> Pump -> Idle;
  Idle -> "Pump after wait" [label="wait"];
  Idle -> Batch [label="ready"];
  "Pump after wait" -> Batch;
  Batch -> Route -> Due -> Update [label="running"];
  Route -> "Close and drain" [label="quit"];
}
```

## Observe a lifecycle transition during dispatch

Register before dispatching ApplicationStarted. State synchronization precedes this callback.

```cpp
using namespace ladybyte::app;
auto started = app.events().subscribe<ApplicationStarted>([&app](const auto &) {
    std::cout << (app.lifecycle() == Lifecycle::running) << '\n';
});
```
