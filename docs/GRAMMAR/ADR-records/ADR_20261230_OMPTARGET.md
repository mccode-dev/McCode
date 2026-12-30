# OpenMP target offload next to OpenACC

## Status

Proposed, see https://github.com/mccode-dev/McCode/pull/3040

## Context

GPU builds need OpenACC with managed memory. That works with `nvc` on NVIDIA
GPUs, but not on LUMI: its AMD GPUs run without unified memory, and the Cray
C compiler offloads with OpenMP.

## Decision

Generate one C file for all targets. `-DOMPTARGET` selects OpenMP target
offload, `-DOPENACC` OpenACC as before, neither the CPU.

- Components and libraries keep their `#pragma acc` lines. After each one that
  needs it, the code generator writes the OpenMP counterpart inside
  `#ifdef OMPTARGET`: `atomic`, `update device`, `update host`,
  `declare create`, `declare copyin` and the launch line of `raytrace_all`.
- The generated header defines `MCGPU` for both GPU builds. `OPENACC` is only
  used for code specific to OpenACC.
- Heap data is copied explicitly by each component with the `mcgpu_*`
  functions of the runtime. A component states that it does so with
  `#define MCGPU_PORTED_<name>`. Without it, the build stops with `#error`.
- The launch line has a constant `thread_limit(128)`. With the variable
  `vecsize`, compilers for AMD GPUs allow for groups of 1024 threads, which
  leaves too few registers per thread. The Cray compiler then spilled 315
  registers per thread to memory, and `Test_MX_crystal` was 5 to 11 times
  slower.

## Consequences

- Instruments run on AMD GPUs, also with MPI.
- Each component must be ported before it can be used with `-DOMPTARGET`. No
  McXtrace component is ported yet.
- `FUNNEL`, OFF geometry and some component options are not available with
  `-DOMPTARGET`.
- The thread limit suits code with many local variables. `Single_crystal` was
  about 20 % slower with it for Rubredoxin on LUMI (one benchmark run each).

mccode-antlr is affected. It writes its own header, launch line and
`#pragma acc` lines, but uses the McCode runtime, where most `OPENACC` guards
are now `MCGPU`. It must define `MCGPU` when `OPENACC` is defined, or its
OpenACC builds get the CPU parts of the runtime. For `-DOMPTARGET` it also
needs the OpenMP lines above. This backend is still in development, so
nothing is changed there and no issue is opened yet. To be settled before
the pull request is merged.

## Behaviour

- No keywords or syntax change. CPU and OpenACC builds are unchanged.
- `OPENACC` together with `OMPTARGET` stops the build.
- `mcrun --openmp` compiles with `OMP` and `OMPFLAGS` from the configuration,
  by default `cc -O2 -fopenmp -DOMPTARGET`.
- `--numgangs` sets the number of teams. `--vecsize` has no effect with
  `-DOMPTARGET`.
