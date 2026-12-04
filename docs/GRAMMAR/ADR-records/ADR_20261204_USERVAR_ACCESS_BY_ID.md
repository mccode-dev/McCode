# Access USERVARS by id through a pointer

## Status

proposed (issue [#3257](https://github.com/mccode-dev/McCode/issues/3257))

## Context

Component USERVARS get the instance index appended by the code generator (`res_pi` in instance 7 becomes `res_pi_7`). Components that write or read them rebuild these names with `sprintf` in INITIALIZE, and then per ray call `particle_getvar`, `particle_getvar_void` or `particle_setvar_void`. Each call compares the name against every particle variable (`str_comp` on GPU). A consumer also needs the producer's instance index, which Res_monitor gets through `COMP_GETPAR3(..., compindex)`.

`particle_getvar` and `particle_getuservar_byid` return only numeric scalars, as `double`. Other types, such as `Rotation`, go through `particle_getvar_void` and a cast.

## Decision

The code generator emits two more functions, next to the existing uservar handlers:

- `int particle_uservar_id(char *name, char *compname, size_t size)`: host only, called once (e.g. in INITIALIZE). It looks up `name`, with `_<_getcomp_index(compname)>` appended when `compname` is given (NULL for an instrument USERVAR). It returns the id, the same id as `particle_getuservar_byid` uses, or -1 if the name is unknown or `size` differs from the declared size (0 skips the check). It is generated after `_getcomp_index()`, at the end of the file, as it needs that and `snprintf`.
- `void* particle_uservar_ptr(_class_particle *p, int id)`: `#pragma acc routine seq`, a `switch` on the id returning the address of the uservar, or NULL.

`mccode-r.h` declares `particle_uservar_id` and adds two macros:

```c
#define PARTICLE_USERVAR_ID(name, compname, type) particle_uservar_id(name, compname, sizeof(type))
#define PARTICLE_USERVAR(p, id, type) (*(type*)particle_uservar_ptr(p, id))
```

`PARTICLE_USERVAR` is an lvalue of the declared type, for reading and writing, for any uservar type. No typed getter per type is generated.

```c
DECLARE    %{ int res_pi_id; %}
INITIALIZE %{ res_pi_id = PARTICLE_USERVAR_ID ("res_pi", NAME_CURRENT_COMP, double); %}  /* producer */
INITIALIZE %{ res_pi_id = PARTICLE_USERVAR_ID ("res_pi", res_sample_comp, double); %}    /* consumer */
TRACE      %{ PARTICLE_USERVAR (_particle, res_pi_id, double) = p; %}
```

cogen now suffixes component uservars with the instance's position in the final component list, as `_getcomp_index()` and `_comp->_index` do. It used the parse-time index, which also counts REMOVABLE components dropped when an instrument is included (e.g. ILL TAS instruments including templateTAS), so the name built from `_comp->_index` did not exist: string writes were silently lost, and id lookup returns -1. mccode-antlr already numbers this way.

No keywords or syntax change.

## Consequences

- Per ray there are no string compares and no `memcpy`, on CPU and GPU. The ids are `int` DECLARE variables, set in INITIALIZE and read-only in TRACE, so they reach the device with the component struct. The pointer is into the ray's own particle, so no atomics are needed.
- Consumers no longer need the producer's `compindex`, `COMP_GETPAR3` or name buffers.
- The size check catches e.g. `double` used for an `int` uservar, not two types of the same size (`double` and `long`).
- A wrong type in `PARTICLE_USERVAR` with a matching size is not detected.
- The string-based functions are unchanged; components that take a variable name from the user (Monitor_nD, Flex_monitor_*, MCPL_output, Sqw_monitor, Sqq_w_monitor) still use them.
- mccode-antlr must generate the same two functions; until then, instruments using the ported components do not compile with it.
- Ids depend on the instrument and on the code generator. From the code, cogen numbers component uservars in instance order and mccode-antlr groups them by component type, so ids must be looked up by name, not hard-coded (this also affects the existing `uid` parameter of Flex_monitor_*). Not verified on generated output.

## Behaviour

- Ported: Source_adapt/Adapt_check, Res_sample/Res_monitor, TOFRes_sample/TOFRes_monitor, Rotator/Derotator, Monochromator_curved. Consumers (and Derotator) exit with an error if the named producer is not found.
- McXtrace: no library component has component USERVARS (Arm has an empty block); only the grammar unittests do. Nothing to port.
- Unittest_USERVARS_TYPES (McStas, McXtrace) resolves ids for an `int`, a `double`, a `Rotation` and a component uservar, checks the size guard, and absorbs the ray if a value does not read back.
- Tested on CPU (macOS arm64, clang): Unittest_USERVARS_TYPES passes; Test_Source_adapt, Test_TasReso, Test_TOFRes_sample, Test_Rotator, Test_DiskChoppers2 and Test_Monochromators `Mono=4` give results identical to the unported components (seed 1000). ILL_H10_IN8, ILL_H13_IN20, ILL_H142_IN12, ILL_H25_IN22, ILL_H53_IN14 and ILL_H8_IN1 run; ILL_H10_IN8 is identical to the unported Monochromator_curved.
- Tested on GPU (Linux, nvc, `--openacc --mpi=8`, 1e6 to 1e8): Unittest_USERVARS_TYPES, Test_Source_adapt, Test_TasReso, Test_TOFRes_sample and all Test_Monochromators cases pass; Test_Rotator compiles and displays (no test value); Test_DiskChoppers2 cases 1-2 give 110 %, as on main. McXtrace was not built.
