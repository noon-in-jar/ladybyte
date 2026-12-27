# Decision record ? LBX browser backend

Status: implemented for review. Scope: WEB-053 through WEB-057.
See [building a web application](./Web.md) for user-facing instructions.

## Decision

Use the standalone LBX Ladybyte profile as the common frontend and C++ emitter.
Select a different implementation of the generated factory interface at build time.
This keeps markup syntax, component props, expressions, preprocessing and source
locations in one compiler. JavaScript has no application model.

The baseline was Ladybyte `f6d8a81` on web and LBX 0.1.0 `aef3184` on main.
In LBX, `src/frontend` scans C++ and parses strict markup into
`include/lbx/ast.h` nodes with source ranges and decoded text edits.
`src/profiles/ladybyte.cc` writes calls for built-ins, qualified aggregate
props, chains, text, fragment roots and style boundaries. The code generator
and writer retain opaque C++ and line directives. `src/dependencies.cc`
and `tools/lbxc` provide dependency scanning and optional maps.
`cmake/LBXFunctions.cmake` mirrors headers and local sources, maintains
the generated file set and defers recoverable conditional diagnostics to the
active preprocessor branch. This path uses explicit generated inputs and
the C++ compiler's include dependencies. For standalone maps use
`lbxc input.lbx --profile ladybyte -o out.cc --source-map out.lbxmap --depfile out.d`.

The design's separate HTML generator would need to reproduce these rules.
Keeping the same AST lowering lets a C++ expression produce a different
subtree on each call. There is no second parser or evaluation of expressions
to manufacture static HTML. Unsupported names and setter types receive
compiler diagnostics at the original LBX lines. Core and native emission
are unchanged.

## Runtime boundaries

The native SDL builder creates widgets through Context and holds Element
pointers, native event connections, paint and layout state. Web and UIKit
use shared portable widget classes and [State](api:ui::declarative::State)
from `modules/ui/include/ladybyte/ui/detail`. Their retained imperative and
declarative implementation lives in `modules/ui/portable`. The rendering
bridge is separate: Web sends DOM operations from `modules/web/runtime.cc`;
UIKit implements the supported projection in `modules/ios/bridge.mm`.
Toolbar is a horizontal stack; checkbox and radio buttons project checked
system symbols, and the switch projects a UISwitch. Both use the same
C++ ToggleModel, radio sibling-group rule and typed CheckedChanged dispatch.
The backend updates native presentation silently; it does not own application
selection state. TextInput and TextArea use native UITextField/UITextView
editors and the same portable C++ value, validator, grapheme length limit
and event dispatch as Web. Marked text remains provisional; successful
committed edits synchronize the projection, rejected edits restore its
snapshot. Numeric widgets share the C++ range model: UIKit uses a
normalized UISlider, a determinate UIProgressView, and a native numeric
text field with step buttons. Slider input and commit dispatch follows
the portable event policy; SpinBox edits commit finite decimals and
relative steps. Separator uses a passive system-colored rule. ComboBox
and Select share the portable selection state and event model; UIKit
projects an anchored scene overlay with a fixed-height UITableView,
reusing cells and converting only visible/selected labels to NSString.
The full existing Web widget set now has a UIKit source projection.
UIKit now evaluates basic CSS using the native parser, shared declaration
values and selector matching. Bundled global/scoped sheets are resolved
without browser or SDL dependencies. Advanced CSS, focus scope APIs and
actual device validation are still pending.
Each target compiles shared application sources for its own architecture;
source-level contracts do not imply a shared binary ABI.

Each portable instance has one active root and a backend handle table.
In `modules/ui/portable/declarative.cc` a mounted record owns its component
closure and children. The closure owns
the component instance until descendants have disconnected. A keyed match
requires a sibling key and the same concrete builder or component type.
Unkeyed matching uses the flattened sibling index and type. Keys normalize
to native strings. A duplicate causes teardown with a source diagnostic.
The native branch and weak reader tokens track render and binding reads.
Dirty ancestors lead to the affected records. Refreshing a binding reevaluates
the bound properties on that element. Component constructor arguments are
used on initial mount. Component and fragment boundaries introduce no DOM
containers.

## Bridge version 1

Use direct [Emscripten interop](https://emscripten.org/docs/porting/connecting_cpp_and_javascript/Interacting-with-code.html)
and a modularized browser loader with native Wasm exceptions. Embind would
provide general class wrappers, lifetime rules and conversions for a boundary
that only needs scalar calls. Direct imports avoid exposing C++ objects.
A command buffer could reduce calls for large trees at the cost of another
encoding and synchronization protocol. No throughput advantage is assumed.

* C++ sends a positive monotonic 32-bit handle, fixed operation name,
  UTF-8 data string and double. Handle zero addresses the root. Strings
  are NUL-terminated, borrowed synchronously, decoded immediately and
  never freed by JS. Embedded NUL is rejected. No JS heap allocation
  crosses into Wasm. The generated loader must retain UTF8ToString even
  with release dead-code elimination.
* The DOM bridge maps kinds to a fixed tag table. It inserts and moves
  existing elements, sets textContent, typed properties, classes and
  approved resource paths. Each node gets one listener per relevant
  event. It looks up the current callback by handle on dispatch.
* Event codes 0, 1, 2 and 3 mean click, input, standalone change and
  change following the same input. Range values travel as doubles.
  Detached, hidden, inert, disabled, stale and invalid numeric events
  are ignored. A microtask flushes after synchronous callbacks. The
  runtime is single-threaded and rejects reentrant rendering.
* Removal disconnects listeners and retires handles. Failed callbacks or
  reconciliation discard the tree and expose a visible error. A fresh
  mount can recover. Fatal loader or Wasm traps may require recreation.
  No native event loop, worker, arbitrary JS evaluation or OS adapter
  is part of this target.

## CSS and deployment

The host packager tokenizes authored CSS and rewrites widget type selectors
to HTML types qualified by zero-specificity :where conditions. It resolves
imports and asset URLs in their source sheet's virtual directory. The
browser applies cascade, layout and animation. Each ordered scoped sheet
group gets a mount-specific token. [CSS @scope](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/At-rules/@scope)
limits matching at the next boundary. Explicit zero-specificity scope
references also allow a rule to match its own root. Global sheets live
until unmount and are shared at document level. A scoped group stays
cached within that mount for reuse.

The deployment unit contains a static shell, bridge, generated JS and Wasm,
JSON with global and scoped CSS and content-addressed assets. Use a single
application per output directory. Public package selection is a deployment
decision. The browser has no privileged VFS access. Native archives, manual
mounts, platform services, localization, native drawing, SSR and hydration
are outside this implementation. Keep the existing CSS work and the
Ladybeat validation milestone independent.
