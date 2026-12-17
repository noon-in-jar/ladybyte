# Ladybyte Development Principles

## 1. Philosophy

Ladybyte is developed with an emphasis on simplicity, correctness, maintainability, and a deep understanding of the underlying technologies.

The objective is not merely to produce functional software, but to build a reliable, well-understood, and carefully engineered application framework and game engine.

Development speed must never take precedence over engineering quality or technical understanding.

## 2. Code Ownership

Contributors are responsible for the correctness and maintainability of everything they submit, including AI-generated work.

You must be able to explain every line of implementation code you commit, including its behavior, limitations, and consequences. The only exception is a temporary platform stub as described below.

## 3. AI-Assisted Development

You may use AI for research, planning, debugging, code review, and code generation. Use your own judgment to verify the results.

- **Builds and graphical assets** may be generated with AI without understanding every generation step. Verify that the build works or inspect the finished asset.
- **Tests for a feature under development** may be generated with AI. Review the assertions against the expected behavior and run the tests before committing.
- **Documentation** may be drafted with AI. A human must review the final text for accuracy and completeness before submission.

### Temporary platform stubs

If a feature on one platform would break the build on another, you may use AI to generate the minimum stubs needed to keep that build working, even if you cannot explain every line. For example, a new macOS feature may require a placeholder Windows header.

Mark each stub with a TODO identifying the affected platform and the work needed to replace the stub. Mention the unfinished work in the pull request so reviewers know which platforms still need an implementation.

## 4. Documentation First

Before implementing functionality, understand the relevant technology.

- Read official documentation and technical specifications.
- Prefer primary sources over unofficial explanations.
- Understand platform-specific behavior and limitations.
- Verify assumptions through experiments and minimal prototypes.
- Document important architectural decisions and implementation constraints.

Documentation must accurately describe implemented behavior rather than intended behavior.

## 5. Simplicity

Prefer the simplest solution that satisfies the actual requirements.

- Avoid unnecessary complexity.
- Avoid premature abstractions.
- Avoid premature optimization.
- Do not implement speculative features.
- Introduce abstractions only when they solve demonstrated problems.
- Prefer explicit behavior over hidden mechanisms.

Complexity must be justified by a concrete technical requirement.

## 6. Feature-Driven Development

Every feature must have a clear purpose and a concrete use case.

- Implement functionality when it is needed.
- Establish requirements before designing an implementation.
- Prefer small, independently verifiable changes.
- Avoid expanding the scope of unrelated work.
- Prioritize working applications over feature completeness.

A small, complete, and reliable subsystem is more valuable than a large, incomplete one.

## 7. Architecture

Ladybyte must maintain a modular and understandable architecture.

- Establish clear responsibilities for each module.
- Minimize coupling between independent subsystems.
- Keep implementation details separate from public interfaces.
- Make resource ownership and lifetime explicit.
- Avoid circular dependencies.
- Introduce architectural changes incrementally.

Architecture must evolve from actual requirements and implementation experience rather than hypothetical future needs.

## 8. Dependencies

External libraries are tools, not substitutes for engineering understanding.

- Prefer established libraries when they provide reliable solutions to complex problems.
- Understand the purpose and limitations of every dependency.
- Avoid unnecessary dependencies.
- Evaluate licensing, portability, maintenance, and performance implications.
- Avoid exposing third-party implementation details through public interfaces unless explicitly intended.

Do not reinvent established solutions without a meaningful technical reason.

## 9. Platform Development

Platform-specific functionality must respect the capabilities and conventions of the underlying operating system.

- Consult official platform documentation.
- Understand native resource lifetimes and threading requirements.
- Avoid assuming that all platforms behave identically.
- Do not simulate unsupported functionality without a clear reason.
- Validate cross-platform abstractions against real platform implementations.
- Explicitly document platform-specific limitations.

Portability must not come at the expense of correctness.

## 10. Testing and Correctness

Testing is an integral part of development, not a separate final stage.

- Write tests alongside implementations.
- Test normal behavior, failure conditions, and edge cases.
- Add regression tests when fixing bugs.
- Validate resource ownership and lifetime.
- Use compiler diagnostics, sanitizers, and debugging tools where applicable.
- Investigate warnings rather than suppressing them without justification.

A successful compilation does not establish correctness.

## 11. Performance

Performance decisions must be supported by measurable evidence.

- Establish correctness before optimizing.
- Measure before making performance-related changes.
- Use appropriate profiling and benchmarking tools.
- Avoid sacrificing maintainability for insignificant improvements.
- Document performance-related trade-offs.

Optimization must address demonstrated problems rather than assumptions.

## 12. Incremental Development

Ladybyte must remain usable throughout its development.

- Keep commits focused and understandable.
- Prefer incremental improvements over large, uncontrolled changes.
- Validate changes before merging them.
- Maintain buildable and testable development states.
- Resolve foundational problems before building dependent functionality.

Progress is measured by reliable functionality, not by the number of implemented features or lines of code.

## 13. Technical Debt

Technical debt must be acknowledged and managed deliberately.

- Do not conceal incomplete or incorrect implementations.
- Document temporary solutions and known limitations.
- Avoid building new functionality on unstable foundations.
- Refactor when there is a demonstrated need.
- Prefer sustainable solutions over short-term convenience.

Temporary decisions must not silently become permanent architectural constraints.

## 14. Continuous Learning

Development is an opportunity to improve technical understanding.

- Accept slower development in exchange for deeper understanding.
- Investigate unfamiliar behavior rather than working around it blindly.
- Learn from mistakes and failed implementations.
- Reevaluate previous decisions when new evidence becomes available.
- Remain willing to simplify or replace an implementation when justified.

The objective is not only to improve Ladybyte, but also to improve the engineering capabilities of its contributors.

## 15. Fundamental Principles

All development decisions should reflect the following principles:

- Understanding over automation.
- Correctness over speed.
- Simplicity over complexity.
- Evidence over assumptions.
- Explicitness over implicitness.
- Maintainability over convenience.
- Quality over quantity.
- Sustainable progress over artificial deadlines.

These principles apply to every module, platform, feature, and contribution within Ladybyte.