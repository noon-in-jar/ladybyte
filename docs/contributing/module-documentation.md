# Documenting a module

Add a module section under `docs/modules/<module>/`. Use the module’s real
namespace, CMake target, library name, headers, dependencies and build
options. Put the canonical SVG at `branding/modules/<module>.svg`, register
its slug and display name in `ladybook_modules` in `conf.py`, and use
`{module-badge} <module>` in MyST. Use `module-cards`, `module-card`,
`module-metadata`, `api-symbol-header`, `dependency-indicator` and
`platform-compatibility` containers to reuse the existing theme. Sidebar
context is inferred from the module’s path.

## Module template

```text
modules/<module>/
  index.md              Overview, metadata, dependencies, quick start
  getting-started.md    Build and link from a complete working project
  guide/index.md        Usage, ownership, failure and lifecycle guides
  api/index.md          Breathe declarations by public component
  examples/index.md     C++23 sources from examples/ using literalinclude
  architecture/index.md Implementation notes and Graphviz diagrams
  compatibility.md      Build, feature delivery and testing evidence
  troubleshooting.md    Common failures and how to diagnose them
  changelog.md          Verified releases and migration guidance
```

Add each section to the landing page’s toctree and each article to its
section toctree. Add a module card to the [module index](../modules/index.md)
and link its API from the [global reference](../reference/api.md).
Keep compatibility headings or labeled links when moving existing content.

## Review and validation

- Register public header roots in Doxygen and exclude internal namespaces and detail headers from the public inventory.
- Explain behavior, parameters, defaults, result and error states, ownership, invalidation and thread affinity beside the declarations. Describe each enum value and public field. Check release history before adding a version tag.
- Render each public symbol once with Breathe. Refer to owning modules for imported types and summarize module-specific specializations or constraints in prose.
- Include full examples from versioned source files. Gate building those examples behind an opt-in CMake option and exercise deterministic examples in CI.
- Record declared functionality, implemented backend support and tested behavior independently. Cite the applicable source, tests and workflows.
- Follow the XML check used by Platform. Keep any exemptions limited to specific signatures or source imports and give a reason beside each one.
- Review new public API with reference coverage, a guide for new behavior, and relevant compatibility and example updates.

```sh
python -m pip install -r docs/requirements.txt
make -C docs html
cmake -S . -B build/doc-examples -DBUILD_TESTING=OFF \
  -DLADYBYTE_WINDOWING=OFF -DLADYBYTE_PLATFORM_EXAMPLES=ON \
  -DLADYBYTE_IMAGE=OFF -DLADYBYTE_MATH=OFF
cmake --build build/doc-examples
```
