# Incoming direction for scatter/absorb logging

## Status

proposed

## Context

ADR_20261213_SCATTER_ABSORB_LOGGING gives Logger_nD the particle at each SCATTER/ABSORB, plus `_p0`, the weight before the event. The McStas 2 Scatter_logger and the shielding loggers of R. Kolevatov also used the velocity before the event:

- the momentum transfer q at a reflection, e.g. to find the m-value a guide needs;
- the neutron capture in the Ni/Ti layers of a supermirror, which depends on q, for gamma production and shielding estimates.

Logger_nD can not get this velocity itself. At the first event in a component, only the generated code knows the state on entry, in the frame of the component.

## Decision

The particle gets the velocity (McStas) or wave vector (McXtrace) before its events, beside `_p0`, and with the same rules:

- `_vx0,_vy0,_vz0` (McStas) or `_kx0,_ky0,_kz0` (McXtrace) in `_class_particle`.
- Set on entry to each component, by the macro `MCLOG_ENTRY` in `mcstas-r.h`/`mcxtrace-r.h`, which cogen now emits in place of `_particle->_p0 = p;`.
- Set again by `SCATTER0_func` after logging, and by `mcsetstate`.

## Consequences

- Three doubles more per particle, three more assignments per component call and per SCATTER.
- Results do not change: nothing reads the fields but Logger_nD.
- Gravity, or a change of velocity without SCATTER, between entry and the event makes the "before" velocity differ from the one just before the event.
- mccode-antlr would need the same fields and `MCLOG_ENTRY` call.

## Behaviour

- `Logger_nD(direction="before")` logs the incoming velocity, `direction="change"` the change, for which the Monitor_nD option `k` is q.
- McStas only: `Logger_nD_capture(capture="Ni" or "Ti", mvalue=m)` logs the weight captured in the coating layers. It INHERITs Logger_nD and sets the weight through the hook below.

## Weight hook for components that INHERIT Logger_nD

Not a cogen change, but part of the same design. `MCLOG_DISPATCH` is now a macro that loops over the loggers, not a function. It expands in the generated `mclog_call`, after all SHAREs. It passes the weight through `LOGGER_ND_WEIGHT(L, _particle, w)`, `(w)` by default. A child component's SHARE (`SHARE INHERIT Logger_nD EXTEND %{...%}`) can `#undef` and `#define` it. This works whatever the order of the parent and child in the instrument, and needs no function pointers. The parent's SHARE is emitted again inside the child's, and its `#ifndef LOGGER_ND_MAX` guard compiles it once.
