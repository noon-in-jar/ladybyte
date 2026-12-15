# Decision record template

Copy this file to the next four-digit number and a short descriptive slug.
Replace the title and add the record to the architecture toctree.

**Status** Proposed  
**Date** YYYY-MM-DD

## Context

What problem, constraints and evidence prompted this decision?

## Decision

What will change and which interfaces are affected?

## Considered alternatives

Which options were evaluated and why were they set aside?

## Consequences

List benefits, costs, risks and migration work.

## References

Link the discussion, implementation and any superseded records.

## Validate a decision that changes Ladybook

```sh
git diff --check
make -C docs html
```
