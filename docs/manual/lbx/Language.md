# Ladybyte XML

LBX adds markup expressions to C++23. This guide uses the `ladybyte` profile
for widget setters, bindings, events and runtime styles. The compiler and
`lbx_add_sources` default to the standalone `core` profile.

Use `.lbx` translation units and
`.lbxh` headers alongside ordinary `.cc` and `.h` files. Include
`<ladybyte/ui/declarative.h>` and bring the [declarative factories](../ui/Declarative.md)
into scope. A generated application links the same libraries as a hand-written
one. The compiler runs on the build host.

```cpp
#include <ladybyte/ui/declarative.h>
#include <format>

struct Counter {
  ladybyte::ui::declarative::State<int> count{0};

  auto render() {
    using namespace ladybyte::ui::declarative;
    return <Panel class="card compact" css="padding: 16px; gap: 8px">
      <Label text={std::format("Count: {}", count.get())} />
      <Button onClick={[this] { count.set(count.get() + 1); }}>Increment</Button>
    </Panel>;
  }
};
```

Mount with `ladybyte::ui::declarative::mount<Counter>(context)`. The existing
driver retains the component and tracks reads of [State](api:ui::declarative::State)
during render.

## Syntax and boundaries

```text
element   = "<" name (space attribute)* space? ("/>" | ">" child* "</" name ">")
fragment  = "<>" child* "</>"
attribute = name ("=" (quoted-string | expression))?
child     = element | fragment | text | expression | comment
expression = "{" C++ "}"
```

- Start a markup expression after `return`, `co_return`, `co_yield`, `throw`,
  `=`, `(`, `{`, a comma, `?` or a single colon. In another operand position,
  parenthesize it, as in `f((<Label />))`. The start of a file and arbitrary
  operator positions are outside these boundaries. There is no whitespace
  between the opening angle and the name. Comparisons after identifiers,
  cast syntax and template argument lists stay in C++.
- Use case-sensitive ASCII identifiers, optional leading and intervening
  `::`, and optionally a balanced terminal template argument list. For
  example, `<Component<Counter> />` constructs a stateful class description.
  Use an alias for complex template arguments with comparison operators.
  Closing names must match exactly. Nest up to 256 elements.
- Separate attributes with whitespace. Bare attributes mean `true`.
  Single and double quotes preserve whitespace and literal backslashes.
  Text runs collapse whitespace to one space and trim both ends. Use
  `{" "}` for significant spaces. Escape reserved characters with
  `&lt;`, `&gt;`, `&amp;`, `&quot;`, `&apos;`, `&#123;` and `&#125;`.
  Other entities are errors. Use a C++ expression for C++ string escapes.
- Whitespace-only text, empty child braces, `{/* comment */}` and
  `<!-- comment -->` contribute no children. Empty attribute expressions,
  duplicate attributes, malformed tags and unknown binding prefixes fail.
- Braces preserve nested blocks, initializer lists, captures, comments,
  character, string and raw string literals. Supply one expression, such as
  `{Box{.expand = true}}`. Normal C++ lookup, conversions, lifetime,
  overload resolution and evaluation order apply. Each expression appears
  once. A factory receives child arguments before chained setters run.
  C++ leaves the order of separate function arguments unspecified.
  Avoid side effects that depend on sibling evaluation order.

## Factories and children

[Document metadata](../ui/DocumentHead.md) provides nonvisual Head, Title, Meta, Link, Style and Base factories. They are configured through the Context, not inserted as widget children.

See [form controls](../ui/Controls.md) for the eight additional controls,
typed change events and numeric, selection and checked bindings.

`Panel`, [`FocusScope`](../ui/FocusManager.md) and `Toolbar` accept descriptions and vectors of descriptions.
The [semantic containers](../ui/SemanticElements.md) use the same child and setter conventions with the updated Ladybyte profile. Literal text inside them becomes a label. `Label` and `Button` take text
children or a text attribute. Multiple text pieces concatenate as strings.
Use explicit conversion for numbers. The empty fragment gives an empty
vector. Fragments flatten in order without mounting a widget. A mounted root
must still yield one description.

```cpp
return <Panel>
  {If(show.get(), [] { return <><Label>One</Label><Label>Two</Label></>; })}
  {IfElse(busy.get(), [] { return <Label>Loading</Label>; },
                      [] { return <Workspace />; })}
  {ForEach(items.get(), [](const auto& item) {
    return <Button key={item.id}>{item.name}</Button>;
  })}
  {ready ? <Label>Ready</Label> : <Label>Waiting</Label>}
</Panel>;
```

Only selected factories run. A conditional operator needs compatible types.
Keys are sibling-local strings or integers. Keep them stable across reorders.
Duplicate sibling keys throw during description construction. CSS IDs are
independent. `MenuBar` takes `Menu` children with a `title`. Use `MenuItem`
with `label` and optional `onInvoked`, or `Separator`. See the
[editor recipe](../../cookbook/LbxDesktop.md).

## Typed properties and custom components

```cpp
namespace editor {
  struct FieldProps {
    std::string name;
    int& value;
    bool disabled = false;
  };

  inline auto Field(FieldProps props, auto... children) {
    using namespace ladybyte::ui::declarative;
    return <Panel>
      <Label enabled={!props.disabled}>{props.name}</Label>
      <Label>{std::to_string(props.value)}</Label>
      {Fragment(std::move(children)...)}
    </Panel>;
  }
}

auto field(int& x) {
  using namespace ladybyte::ui::declarative;
  return <editor::Field name="X" value={x}><Button>Reset</Button></editor::Field>;
}
```

A plain tag calls its C++ name with positional children. Named props add
a leading argument, here `editor::FieldProps{.name = "X", .value = (x)}`.
Declare the aggregate beside its factory. Supply fields in declaration order
as required by C++23. Omitted fields use aggregate defaults. References or
types with deleted default constructors can enforce required fields. Use
`std::optional` for optional data and typed callbacks for custom events.
Unknown designators and invalid conversions are native compile errors.
`class` spells the field `classes`. For another type, constructor, field
order or validation policy, pass one explicit `props={makeFieldProps(x)}`
argument instead of individual fields. Use `props={FieldProps{...}}`
to supply an aggregate when no named fields are present. Template factory
`Field<T>` uses `FieldProps<T>`. A custom component can accept a string,
a fragment vector or individual move-only descriptions after its props.

The final names of built-in factories have special handling even when
qualified. On custom components `key` and `on:EventType` apply to the
returned description. Other names, including `onClick`, belong to its props.
Return a compatible builder for chained operations. Stateful components
can receive a constructor argument through `<Component<MyClass> props={arg} />`.
Matching instances keep their original constructor arguments.

## Events, bindings and styling

- Built-in attributes call builder methods. Use `id`, `class`, `css`,
  `enabled`, `visible`, `box`, bare `expand`, `text`, `ref` and `key`.
  Class lists split on whitespace. Expressions can supply dynamic classes
  or declarations. The existing [UI style subset](../ui/Styles.md) applies.
  Load external styles with the context. LBX does not expand SCSS.
- Use `onClick` on a button with a nullary action or a callback accepting
  the event. `on:app::Changed={handler}` emits `.template on<app::Changed>(handler)`.
  Use a custom factory for a different dispatcher selector. The mounted
  tree owns connections. Capture durable values, especially inside loops.
- `bind:text={count}` binds string or numeric State. A copyable reader
  such as `bind:text={[count] { return std::to_string(count.get()); }}`
  can transform reactive reads. `bind:visible` and `bind:enabled` accept
  boolean State. Do not supply a setter and binding for the same property.
  Call `context.update()` outside the application loop to flush pending work.
- Supply a matching `ElementRef<ladybyte::ui::Label>` to `ref`. Copies
  share a slot. Check `get()` before use and never retain the borrowed
  pointer across detachment. Use the context on its owning UI thread.

## Preprocessing and diagnostics

Translation precedes native preprocessing. Directives and continued macro
definitions pass through. Put conditional directives around entire C++
statements or complete markup expressions. CMake enables
`--defer-conditional` so recoverable markup errors in conditional branches
become guarded `#error` directives. The target compiler applies its actual
definitions, include paths and guards. Both branches must be lexically
scannable. Do not split a tag, literal or brace expression across branches.
Macros producing markup, directives among literal children, token splicing
across markup boundaries and arbitrary C++ preprocessing-token tricks are
unsupported. Keep markup outside macro arguments that depend on commas or
line directives. The scanner is lexical and does not resolve C++ types.

```sh
lbxc --profile ladybyte editor.lbx --check -I include
lbxc --profile ladybyte editor.lbx --dump-tokens
lbxc --profile ladybyte editor.lbx --dump-ast
lbxc --profile ladybyte editor.lbx -o out/editor.cc --depfile out/editor.d
lbxc --profile ladybyte components/actions.lbxh -o out/components/actions.lbxh
lbxc --help
lbxc --version
```

Without an output path, translation writes to stdout. Inspection modes
print source positions. Strict checking examines all branches and attempts
line-based recovery. Diagnostics count bytes from column one. Generated
`#line` directives identify original files and lines. Native columns refer
to generated syntax. The optional Make depfile follows local literal
includes recursively, deduplicates cycles, and conservatively visits
conditional includes it can resolve. Macro includes, system search paths
and missing conditional headers are left to native compilation.

## Build and include rules

Clone [LBX](https://github.com/noon-in-jar/lbx) beside Ladybyte as `../lbx`
or set `LADYBYTE_LBX_SOURCE_DIR` to its checkout. Enable
`LADYBYTE_BUILD_LBX` before adding Ladybyte. For an installed
standalone compiler use `find_package(LBX 0.1 CONFIG REQUIRED)`.
Link the target to `ladybyte::ui` and any other runtime libraries separately.

```cmake
add_executable(editor main.cc document.cc)
lbx_add_sources(editor PROFILE ladybyte editor.lbx editor.lbxh include/actions.lbxh
    INCLUDE_DIRECTORIES include)
target_link_libraries(editor PRIVATE ladybyte::application ladybyte::ui_declarative)
```

Call the helper once per target from its source directory after
listing ordinary files. List all LBX inputs under that directory. Use
a separate out-of-source build tree. Headers retain their paths under
`lbx/<target>/<input-list-hash>/` and form the public `lbx_headers` file set.
Read the target property `LBX_GENERATED_DIR` for the actual include root.
An `INTERFACE` library can provide just the headers. Consumers
link the library and include its generated headers. Install the file set
when exporting a component library. Use distinct include namespaces
for libraries with coinciding relative paths. For cross builds, point
`LBX_HOST_COMPILER` at a host executable or put it on the host search path.

Quoted includes search beside their includer first. The helper mirrors
listed local `.cc` and `.h` files and sibling `.h` files in participating
directories with CMake's copy-only configure step. Ordinary source paths
in diagnostics and `__FILE__` therefore reflect their build copies. List
additional header directories with `INCLUDE_DIRECTORIES`. Use ordinary
target include paths for external native headers. Avoid placing raw LBX
headers beside unmirrored quoted consumers or ahead of generated include
paths. Prefer angle includes from other targets. Guards, pragma once,
relative paths and permitted include cycles retain native semantics.
Compile source files separately. The build tool tracks the compiler and
each input, and native compilation tracks transitive header changes.

The [compiler API](https://github.com/noon-in-jar/lbx/blob/main/include/lbx/compiler.h)
is available through `lbx::compiler`. Pass `lbx::Profile::ladybyte` to
parsing, syntax checking and dependency discovery for Ladybyte UI sources.

## Runtime styles

See [external styles](../ui/ExternalStyles.md) for file-level and block-local `@style` declarations, scope boundaries and registration order.


### Contextual rich inline text

The Ladybyte profile supports nested phrasing elements in Label, H1–H6, P, Pre and Blockquote, e.g. `<P>Hello <Strong>world</Strong>!</P>`. These lower to one shared RichText description, not child widgets. See [rich inline text](../ui/SemanticElements.md#rich-inline-text) for the full initial tag and attribute list and limitations. The Core profile does not reinterpret these names.

The Ladybyte profile also supports contextual `<A href="...">...</A>` inline anchors. Each link activation publishes `ui::LinkActivated` to an owning text block's `onLinkActivated` handler; the host controls navigation. Unsafe URL schemes and nested anchors are not allowed.
