# 0001 · Build Ladybook from the source tree

**Status** Accepted  
**Date** 2026-12-13

## Context

Tutorials and declarations change together. Maintaining separate copies of
C++ signatures makes it easy to publish stale information.

## Decision

Keep MyST pages and examples in Git. Sphinx builds a searchable Furo site
with Graphviz diagrams. Doxygen scans public headers and Breathe renders
the XML. GitHub Actions checks the site and publishes main to GitHub Pages.

## Considered alternatives

Standalone Doxygen HTML would split navigation and search. Handwritten API
tables would require another edit for every signature change.

## Consequences

Authors need a separate documentation environment. Engine consumers have
no new dependencies. Reviewers check comments while CI checks Sphinx
warnings and compiles the introductory example.

## References

[Header standard](../../contributing/index.md) and [generated API](../../reference/api.md).

## Build the documented pipeline

```sh
make -C docs html
```
