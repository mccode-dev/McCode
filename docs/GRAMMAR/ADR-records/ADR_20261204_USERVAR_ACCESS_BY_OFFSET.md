# Access USERVARS by offset

## Status

proposed (issue [#3257](https://github.com/mccode-dev/McCode/issues/3257))

## Context

Component USERVARS get the instance index appended by the code generator (`res_pi` in instance 7 becomes `res_pi_7`). Components rebuild these names with `sprintf` in INITIALIZE and per ray call `particle_getvar`, `particle_getvar_void` or `particle_setvar_void`, which compare the name with every particle variable (`str_comp` on GPU). Consumers also need the producer's index, through `COMP_GETPAR3(..., compindex)`.

cogen appended the parse-time index, which also counts REMOVABLE components that are dropped when an instrument is included (e.g. the ILL TAS instruments including templateTAS). The name built from `_comp->_index` then did not exist, and the string writes were silently lost.

## Decision

The runtime gets one host function and one macro:

```c
long particle_uservar_offset(char *name, char *compname);  /* mccode-r.c */
#define PARTICLE_USERVAR(p, offset, type) (*(type*)((char*)(p) + (offset)))
```

`particle_uservar_offset` appends `_<_getcomp_index(compname)>` when `compname` is given (NULL for an instrument USERVAR), finds the address with the generated `particle_getvar_void` and returns its byte offset in `_class_particle`. It exits with an error if the uservar does not exist. `PARTICLE_USERVAR` is an lvalue of the given type.

```c
DECLARE    %{ long res_pi_off; %}
INITIALIZE %{ res_pi_off = particle_uservar_offset ("res_pi", res_sample_comp); %}
TRACE      %{ PARTICLE_USERVAR (_particle, res_pi_off, double) = p; %}
```

cogen numbers the component instances before it writes the header, so the uservar suffix is the instance's position in the final component list, the same as `_getcomp_index()` and `_comp->_index`. mccode-antlr already numbers them this way.

No keywords or syntax change. No new generated functions.

## Consequences

- Per ray there are no string compares, no function call and no `memcpy`, on CPU and GPU. The offsets are DECLARE variables, read-only in TRACE, and point into the ray's own particle, so no atomics are needed.
- Consumers no longer need the producer's `compindex`, `COMP_GETPAR3` or name buffers, nor their own error checks.
- Works with both code generators, as both generate `particle_getvar_void`.
- The type given to `PARTICLE_USERVAR` is not checked against the declared type.
- Components that take a variable name from the user (Monitor_nD, Flex_monitor_*, MCPL_output, Sqw_monitor, Sqq_w_monitor) still use the string-based functions.

## Behaviour

- In instruments that drop REMOVABLE components, component uservar names change (e.g. `ncol_10` becomes `ncol_6`); a name given by hand, such as `user1="ncol_10"` in Monitor_nD, must follow.
- Ported: Source_adapt/Adapt_check, Res_sample/Res_monitor, TOFRes_sample/TOFRes_monitor, Rotator/Derotator, Monochromator_curved. McXtrace has no library component with component USERVARS.
