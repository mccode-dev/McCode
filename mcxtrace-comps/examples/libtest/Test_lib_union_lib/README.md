# The `Test_lib_union_lib` Instrument

*McXtrace: Smoke test: builds and runs with the library union-lib in the instrument.
Also checks that inside_function never reports a volume as completely
within a mesh parent, as a mesh may be non-convex.
The instrument exits in INITIALIZE if the check fails.*

## Identification

- **Site:** libtest
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Fails to compile or link if the library does not build with the runtime.
Tests: mccode-dev/McCode#3216
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=1000**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_union_lib.instr) for `Test_lib_union_lib.instr`.

---
