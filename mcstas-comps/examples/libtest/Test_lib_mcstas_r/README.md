# The `Test_lib_mcstas_r` Instrument

*McStas: Unit test of the McStas runtime mcstas-r: propagation to a plane with gravity.*

## Identification

- **Site:** libtest
- **Author:** 
- **Origin:** 
- **Date:** 

## Description

```text
Every ray rises at 1 m/s under gravity, which takes it about 5 cm up.
Even rays start 1 cm below the plane y=0 and must end on it.
Odd rays start 1 m below it, never reach it, and must be absorbed.
So half the rays reach the monitor, each with weight 1.
```

## Examples

- **Test: Ncount=1000 Detector: PSD_I=500**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| Ncount | 1 | Number of rays to simulate (overrides -n) | 1000 |

## Links

- [Source code](Test_lib_mcstas_r.instr) for `Test_lib_mcstas_r.instr`.

---
