# Engine modules

## Core

Core reports the version embedded when the library was built. Include
`<ladybyte/core.h>` and link `ladybyte-core`, or use the umbrella
`<ladybyte.h>` and `ladybyte` as in the [example](../tutorials/index.md).
Core depends on the [generated version header](../architecture/index.md)
at build time. It has no UI or third-party runtime dependency.

{cpp:func}`ladybyte::core::version` needs no initialization or shutdown.
The library owns the returned string for the program's lifetime.
Do not modify or free it. The implementation reads a string literal and
the public header makes no explicit threading guarantee.

```{note}
The string describes the linked library. It does not query Git at runtime
or identify the host platform. See [platform coverage](../platforms/index.md).
```

## UI placeholder

`ladybyte-ui` builds a static archive from a source file that includes
`<ladybyte/ui.h>`. The namespace is empty. The target shares Core's version
build step but does not link Core. It has no widgets, lifecycle, resources
or thread contract. Both targets are included by `ladybyte`.

See the [generated reference](../reference/api.md) for declarations
and the [roadmap](../releases/index.md) for future modules.
