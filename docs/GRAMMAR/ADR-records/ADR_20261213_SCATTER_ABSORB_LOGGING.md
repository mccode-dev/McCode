# Scatter/absorb logging

## Status

proposed

## Context

Users want to see where in an instrument particles scatter or are lost, for example along a guide, in a common frame. A first prototype counted SCATTER events in each component. A general solution should histogram any Monitor_nD variables at every SCATTER and ABSORB in a range of components, with several loggers per instrument, on CPU and GPU.

## Decision

A component, `Logger_nD`, does the logging. The runtime and cogen only give it a hook. No keywords or syntax change.

- SCATTER and ABSORB call the runtime functions `SCATTER0_func` and `ABSORB_func` instead of inline code.
- The particle gets `_p0`, its weight on entry to the current component (cogen sets it before each component call) or at its last SCATTER. `SCATTER0_func` logs `_p0 - p` as lost when the weight dropped, and `p` as scattered. `ABSORB_func` logs the weight as lost.
- Both call `mclog_call(_particle, w, absorbed)`. cogen emits it right after the component SHAREs:

```c
#pragma acc routine seq
void mclog_call(_class_particle *_particle, double w, int absorbed) {
#ifdef MCLOG_DISPATCH
  MCLOG_DISPATCH(_particle, w, absorbed);
#endif
}
```

- The instrument struct gets `Rotation _rotation_absolute[]` beside `_position_absolute[]`, read with `ROT_A_COMP_INDEX(index)`, so a logger can move an event from the frame of component `_particle->_index` into its own.
- Logger_nD's SHARE keeps all loggers in one table (`#pragma acc declare create`) and defines `MCLOG_DISPATCH`. Each event goes into every logger whose range holds the component, through `Monitor_nD_Trace`.

## Consequences

- No function pointers or host pointers, so the same code runs on GPU. Monitor_nD's GPU limits apply: no `auto` limits, and a bounded list buffer.
- Without a logger, `mclog_call` is empty. SCATTER costs one function call more than before: ILL_H15_IN6 ran in 8.1 s against 7.9 s.
- Results do not change: logging reads a copy of the particle and uses no random numbers.
- Only one component type can define `MCLOG_DISPATCH` per instrument.
- A component whose TRACE does many reflections but one SCATTER (e.g. Bender) shows its losses lumped at that SCATTER.
- mccode-antlr would need the same three generated pieces: `_p0`, `_rotation_absolute` and `mclog_call`.

## Behaviour

- `Logger_nD(first, last, options, absorb)` logs the scattered (`absorb=0`) or lost (`absorb=1`) weight of every SCATTER/ABSORB in components `first`..`last`, in its own AT/ROTATED frame. `options` are Monitor_nD options.
- At most 16 loggers per instrument.
