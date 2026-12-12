# The `Test_lib_pol_lib` Instrument

*McStas: Unit test of the library pol-lib: field stack and spin precession.*

## Identification

- **Site:** libtest
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Fails to compile or link if the library does not build with the runtime.
Each ray also checks, with weight 0 on failure:
- precession in a uniform field over a known flight time, with and
without gravity, against the analytic Larmor rotation
- that a negative flight time (backpropagation) reverses the precession
- the field of a rotated, displaced Majorana field at its own origin
- precession in a field along x whose strength grows along gravity: the
spin angle tells the parabola (a 1.2 cm fall) from a straight line
- that a copy of the particle keeps its field stack after the original pops
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=1000**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_pol_lib.instr) for `Test_lib_pol_lib.instr`.

---
