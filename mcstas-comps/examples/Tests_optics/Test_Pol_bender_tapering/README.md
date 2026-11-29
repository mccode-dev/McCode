# The `Test_Pol_bender_tapering` Instrument

*McStas: Cross-check of Pol_bender_tapering against Pol_bender.*

## Identification

- **Site:** Tests_optics
- **Author:** Peter Willendrup
- **Origin:** DTU
- **Date:** November 2026

## Description

```text
Compares Pol_bender_tapering (bender=1) with Pol_bender (bender=0) for a single
untapered channel with absorbing top and bottom walls and non-polarising m=2
side walls. Pol_bender uses the analytic reflectivity, Pol_bender_tapering a
tabulated copy of it (Test_Pol_bender_tapering_reflect.dat) and the mock
channel file Test_Pol_bender_tapering_channel.dat. A large entry_radius
approximates the flat entry of Pol_bender. Gravity is off in both.
```

## Examples

- **Test: bender=1 Detector: psd_I=0.0189025**
- **Test: bender=0 Detector: psd_I=0.0188785**

## Input parameters

Parameters in **boldface** are required; the others are optional.

| Name | Unit | Description | Default |
|------|------|-------------|---------|
| bender | 1 | 1: Pol_bender_tapering, 0: Pol_bender | 1 |
| guideLength | m | Bender length | 2 |
| guideRadius | m | Bender radius of curvature | 50 |

## Links

- [Source code](Test_Pol_bender_tapering.instr) for `Test_Pol_bender_tapering.instr`.

---
