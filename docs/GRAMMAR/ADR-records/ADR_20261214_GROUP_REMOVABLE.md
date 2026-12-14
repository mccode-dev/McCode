# Use retained component indices for GROUP

## Status

Proposed

## Context

When an included instrument drops a REMOVABLE component, the parser still
counts it when recording GROUP boundaries. The C generator then renumbers
the retained components but not the boundaries. A scattering ray can skip
one component after the group for each earlier removal.

## Decision

Assign the one-based TRACE index from the number of already retained
components in the parser. Only retained members set GROUP boundaries.
Remove the redundant renumbering pass in the C generator. Keep the separate
declaration count for automatically generated COPY names.

## Consequences

McStas and McXtrace use the same indices for component instances and GROUP
boundaries in both TRACE layouts. No syntax changes. Recompile affected
instruments; their simulated intensities can change.

## Behaviour

The first retained member marks group entry. Scattering resumes execution
immediately after the last retained member. A ray that misses every member
is absorbed there. A REMOVABLE component retained in a standalone instrument
still counts normally.
