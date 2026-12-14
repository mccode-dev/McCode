# The `Test_Elliptic_guide_gravity_capture` Instrument

*McStas: Test of Elliptic_guide_gravity_capture against Logger_nD_capture*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup (with AI assistance)
- **Origin:** DTU
- **Date:** December 2026

## Description

```text
Two 10 m elliptic guides in a row, both Elliptic_guide_gravity_capture:
'g' with one m for all walls, 'g2' with two 5 m segments of m=1.5 and m=3.
They histogram the weight captured in the Ni and Ti layers of their own
coating along z from the source (g_Ni, g_Ti, g2_Ni, g2_Ti).

The loggers 'ni' and 'ti' (Logger_nD_capture, mvalue=m) log guide 'g':
g_Ni_I = ni_I and g_Ti_I = ti_I. For 'g2' only the component knows the
m of each segment.

The instrument has no plain Elliptic_guide_gravity, which also tests that
the component builds on its own.
```

## Examples

- **Test: Detector: g_Ni_I=0.000702736**
- **Test: Detector: ni_I=0.000702736**
- **Test: Detector: g_Ti_I=0.000226027**
- **Test: Detector: g2_Ti_I=7.10056e-05**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| m | 1 | m-value of the coating of guide g | 2 |

## Links

- [Source code](Test_Elliptic_guide_gravity_capture.instr) for `Test_Elliptic_guide_gravity_capture.instr`.
- <a href="Elliptic_guide_gravity_capture.html">Elliptic_guide_gravity_capture</a>
- <a href="Logger_nD_capture.html">Logger_nD_capture</a>

---
