# Ladybyte CSS agent guidance

This module was written using AI. Human review of implementation, tests and
documentation is still required. Follow the repository AGENTS.md and
[development principles](../../DEVELOPMENT.md).

- Read [the module contract](README.md) and the [manual](../../docs/manual/css/Stylesheet.md)
  before changing syntax. Check the linked W3C and Sass references for the
  behavior being added. Document deviations and unsupported cases.
- Keep parsing independent of windows, the UI tree and rendering. Treat input
  as data. Do not fetch imports, access files or run an external compiler.
- Preserve original byte ranges, including across SCSS expansion. Token text
  borrows input. AST text and diagnostics must survive input destruction.
- Add a successful example and malformed input tests for grammar changes.
  Check termination, nesting and expansion bounds. Keep CSS and SCSS cases
  separate where syntax differs.
- Build the standalone library and run the CSS tests as described in README.md.
  Rebuild the manual after changing public contracts.
