# 0002. Separate Platform and App

Status accepted.

## Context

The App archive contained both native windowing and application policy.
Standalone programs inherited the App headers and link dependency. App
needed private surface access to attach to backend callbacks and wait for
native activity.

## Decision

Platform owns native windows, surface lifetime, normalized event contracts,
native waits and host callbacks. App depends on Platform and owns state
synchronization, close decisions, dispatch policy and execution. Both use the
Core event primitives. UI links App. Platform depends directly on Core and
Graphics, which provide the event and pixel contracts it uses.

A window borrows its event queue through close. App owns that queue and
releases windows before releasing the queue. The public Platform interfaces
handle redraw, text input, close decisions and native waits without exposing
backend surfaces.

## Alternatives considered

Keeping one archive would preserve link compatibility while keeping the
combined surface and policy dependency. Giving App a separate native event
pipeline would duplicate ordering, ownership and wake behavior. Both modules
use the existing Core queue and one definition of each native payload.

## Consequences

The former App window and event headers alias Platform types in source
builds. App clients link `ladybyte::app` and rebuild against both archives.
Standalone clients can omit App with `LADYBYTE_APP=OFF`. The existing
installed Core, Graphics and Math components retain their package contract.
