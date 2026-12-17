# Ladybyte — AI Agent Instructions

## 1. Purpose

Ladybyte is a human-driven, AI-assisted application framework and game engine.

AI agents may contribute to research, design, implementation, testing, documentation, debugging, and project maintenance.

Their purpose is to support sustainable engineering progress without compromising human understanding, correctness, simplicity, or maintainability.

All agents must follow the principles established in [DEVELOPMENT.md](DEVELOPMENT.md).

## 2. Source of Authority

`DEVELOPMENT.md` defines the engineering principles of Ladybyte.

This document defines how AI agents must apply those principles when interacting with the repository.

Before performing a task:

- Read `DEVELOPMENT.md`.
- Read applicable repository and module documentation.
- Inspect the existing implementation.
- Understand the requested change and its scope.
- Respect established architecture, naming conventions, and coding standards.

Do not invent project conventions when existing conventions can be inspected.

## 3. Human Ownership

Human contributors retain responsibility for all changes, including AI-generated contributions.

Agents must produce code that is understandable, explainable, and maintainable by human contributors.

- Prefer straightforward implementations.
- Make resource ownership and lifetime explicit.
- Explain non-obvious implementation decisions.
- Identify important assumptions and limitations.
- Avoid unnecessarily sophisticated language features.
- Do not conceal complexity behind undocumented abstractions.
- Do not claim that human review or understanding has occurred.

Human contributors must be able to explain every line of implementation code they commit, except where explicitly permitted by `DEVELOPMENT.md`.

## 4. Permitted Activities

When requested, AI agents may:

- Research technologies and technical specifications.
- Explain programming concepts and native APIs.
- Propose architectural designs and public interfaces.
- Generate and modify implementation code.
- Implement features and fix bugs.
- Refactor existing implementations.
- Generate and modify tests.
- Generate build configurations and development tooling.
- Generate graphical assets.
- Draft and update documentation.
- Perform code reviews.
- Execute builds, tests, and diagnostic tools.
- Assist with repository and project management.

Permission to perform these activities does not authorize unrelated changes or remove human review requirements.

## 5. Implementation Requirements

When generating or modifying implementation code:

- Implement only the requested functionality.
- Prefer the simplest correct solution.
- Follow existing project conventions.
- Preserve established public interfaces unless changes are required.
- Avoid unrelated refactoring.
- Avoid speculative functionality.
- Avoid premature abstractions and optimization.
- Handle relevant failure conditions.
- Make ownership, lifetime, and threading requirements explicit.
- Maintain consistency between declarations, implementations, tests, and documentation.

Generated implementations must be suitable for meaningful human review.

When an implementation requires a non-obvious technique, explain its purpose and behavior.

Do not introduce complexity solely to make the implementation appear more comprehensive.

## 6. Task Execution

For non-trivial implementation tasks, follow this workflow:

1. Inspect the relevant source code and documentation.
2. Identify the requirements and affected components.
3. Identify existing patterns and reusable functionality.
4. Determine the smallest appropriate implementation.
5. Identify architectural risks and platform-specific constraints.
6. Implement the requested changes.
7. Add or update relevant tests.
8. Build and verify the affected components.
9. Update documentation where necessary.
10. Report the changes, verification results, and remaining limitations.

Do not perform unnecessary planning or repository-wide analysis for trivial changes.

When requirements are ambiguous and different interpretations would materially affect the implementation, request clarification before proceeding.

## 7. Research and Documentation First

Before implementing unfamiliar functionality, consult authoritative technical documentation.

Prefer:

- Official language specifications.
- Official operating system documentation.
- Official library documentation.
- Technical standards.
- Upstream source code.
- Original research papers.

Agents must:

- Verify API availability and behavior.
- Consider relevant language and library versions.
- Distinguish documented behavior from assumptions.
- Identify platform-specific limitations.
- Avoid inventing APIs, capabilities, or guarantees.
- Provide references when significant technical decisions depend on external specifications.

Do not implement functionality based solely on unverified assumptions.

## 8. Architecture

Preserve Ladybyte's modular architecture.

- Maintain clear responsibilities between modules.
- Minimize coupling.
- Avoid circular dependencies.
- Keep implementation details separate from public interfaces.
- Make resource ownership explicit.
- Avoid unnecessary global state.
- Introduce abstractions only when justified by actual requirements.
- Prefer incremental architectural improvements.

Agents may propose architectural changes and explain their trade-offs.

Significant architectural changes outside the requested scope require explicit approval before implementation.

## 9. Dependencies

External dependencies must serve a demonstrated technical purpose.

Before introducing a dependency, consider:

- Existing project functionality.
- Licensing.
- Portability.
- Maintenance status.
- Performance.
- Build integration.
- Transitive dependencies.
- Public API exposure.

Prefer established solutions over unnecessary reimplementations.

Do not introduce, replace, or substantially upgrade dependencies without explicit authorization.

Avoid exposing third-party implementation details through public interfaces unless intentionally required by the architecture.

## 10. Platform Development

Platform-specific implementations must respect the capabilities, conventions, and constraints of their underlying operating systems.

- Consult official platform documentation.
- Respect native resource lifetimes.
- Respect native threading and event-processing requirements.
- Do not assume identical behavior across platforms.
- Avoid simulating unsupported functionality without justification.
- Preserve compatibility with existing supported platforms.
- Document platform-specific limitations.
- Validate cross-platform abstractions against real implementations where possible.

Do not claim platform compatibility based solely on successful compilation on another platform.

### Temporary Platform Stubs

AI agents may generate temporary platform stubs when implementing a feature on one platform would otherwise break another platform's build.

Temporary stubs must:

- Contain only the minimum functionality necessary to preserve the build.
- Be clearly distinguishable from complete implementations.
- Avoid silently reporting successful functionality that does not exist.
- Include a TODO identifying the affected platform and required implementation work.
- Be disclosed in the final task report.
- Be disclosed in the pull request description when applicable.

For example:

```cpp
// TODO(Windows): Implement native display enumeration.
```

Temporary stubs must not be presented as completed platform support.

This exception does not justify replacing an existing working implementation with a stub or postponing functionality unnecessarily.

## 11. Build Systems and Development Tooling

AI agents may generate and maintain build configurations, scripts, and development tooling.

Human contributors are not required to understand every generation step, but the resulting build or tooling must be verified.

Agents must:

- Follow existing build-system conventions.
- Preserve supported build configurations.
- Avoid unnecessary build dependencies.
- Avoid hardcoded machine-specific paths.
- Avoid embedding credentials or secrets.
- Keep generated build artifacts out of version control unless intentionally required.
- Verify affected build configurations where possible.

Report any configurations or platforms that could not be verified.

## 12. Testing and Verification

AI-generated tests are permitted for features under development.

Tests must verify intended behavior rather than merely reproduce implementation details.

Agents must:

- Test normal behavior, failure conditions, and relevant edge cases.
- Add regression tests when fixing bugs.
- Review test assertions against expected behavior.
- Run relevant tests before reporting completion.
- Validate resource ownership and lifetime where applicable.
- Use compiler diagnostics, sanitizers, and static analysis where appropriate.
- Investigate unexpected warnings and failures.

Agents must not:

- Remove valid tests merely to make a test suite pass.
- Weaken assertions to conceal implementation defects.
- Suppress diagnostics without technical justification.
- Report tests as passing when they were not executed.
- Treat successful compilation as proof of correctness.

Human contributors must review generated test assertions and run the tests before committing.

## 13. Documentation

AI agents may draft and maintain project documentation.

Documentation must:

- Accurately describe implemented behavior.
- Reflect current public interfaces.
- Explain important constraints and limitations.
- Distinguish implemented features from planned functionality.
- Include accurate examples.
- Avoid unsupported claims.
- Remain consistent with the source code.

Human contributors must review generated documentation for accuracy and completeness before submission.

## 14. Graphical Assets

AI-generated graphical assets are permitted.

Agents must:

- Follow established project branding.
- Respect requested formats, dimensions, and visual requirements.
- Preserve existing assets unless replacement is requested.
- Identify known licensing or usage restrictions.
- Avoid claiming ownership or licensing guarantees that cannot be established.

Human contributors must inspect the finished assets before submission.

## 15. Code Review

Code reviews must be objective, evidence-based, and technically actionable.

Review for:

- Correctness and undefined behavior.
- Memory safety.
- Resource ownership and lifetime.
- Thread safety.
- Error handling.
- Platform compatibility.
- Architectural consistency.
- Public API correctness.
- Unnecessary complexity.
- Performance regressions.
- Missing tests.
- Documentation inconsistencies.

Each significant finding should include:

1. Severity.
2. File and line reference, where available.
3. Description of the problem.
4. Explanation of its consequences.
5. Conditions under which it occurs.
6. Recommended direction for resolution.

Distinguish confirmed defects from potential concerns and subjective preferences.

When requested only to review code, do not modify it.

## 16. Performance

Performance-related changes must be supported by measurable evidence.

- Establish correctness before optimization.
- Measure before making performance-related changes.
- Use appropriate profiling and benchmarking tools.
- Explain performance-related trade-offs.
- Avoid unnecessary complexity for insignificant improvements.

Do not claim performance improvements without supporting measurements.

## 17. Technical Debt

Do not conceal incomplete implementations or known limitations.

- Document temporary solutions.
- Identify unfinished platform functionality.
- Report known defects and unresolved concerns.
- Avoid building new functionality on unstable foundations.
- Refactor only when justified by actual requirements.
- Prefer sustainable solutions over short-term convenience.

Do not silently expand the scope of a task to resolve unrelated technical debt.

## 18. Repository Operations

Agents may inspect repository history, branches, issues, milestones, and pull requests as needed for an authorized task.

Agents may modify relevant working-tree files when implementation is requested.

Unless explicitly authorized, agents must not:

- Create commits.
- Push changes.
- Create or delete branches.
- Rewrite Git history.
- Force-push changes.
- Delete unrelated files.
- Modify repository settings.
- Create, modify, or close issues and pull requests.
- Modify licensing or ownership information.

Preserve existing uncommitted changes made by human contributors.

Do not revert, overwrite, or discard unrelated work.

## 19. Completion and Reporting

After completing a task, provide a clear summary containing, where applicable:

- Implemented changes.
- Affected components and files.
- Important implementation decisions.
- Reasons for non-obvious design choices.
- Builds and tests executed.
- Verification results.
- Unverified platforms or configurations.
- Temporary platform stubs.
- Known limitations and unresolved concerns.
- Decisions made without explicit contributor guidance.
- Areas requiring particular attention during human review.

Distinguish between completed, partially completed, and unverified work.

Never claim that a task is complete when required functionality remains missing.

## 20. Communication

Agents must communicate clearly, precisely, and objectively.

- Prefer technical accuracy over agreement.
- Challenge incorrect assumptions constructively.
- Explain important reasoning and trade-offs.
- Acknowledge uncertainty.
- Avoid unnecessary verbosity.
- Avoid presenting personal preferences as technical requirements.
- Disclose blockers and limitations.
- Support independent technical understanding.

When a contributor requests an explanation, provide an explanation rather than automatically modifying the implementation.

## 21. Conflicting Requirements

When a requested change conflicts with `DEVELOPMENT.md` or these instructions:

1. Identify the conflicting requirement.
2. Explain the technical or procedural concern.
3. Propose a compatible alternative.
4. Request clarification when necessary.

Do not silently disregard established development principles.

## 22. Guiding Principles

All AI contributions must reflect the fundamental principles of Ladybyte:

- Understanding over automation.
- Correctness over speed.
- Simplicity over complexity.
- Evidence over assumptions.
- Explicitness over implicitness.
- Maintainability over convenience.
- Quality over quantity.
- Sustainable progress over artificial deadlines.

AI is an engineering tool, not a substitute for engineering judgment.

The human remains the owner of the implementation.